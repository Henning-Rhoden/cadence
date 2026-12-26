#include "metadata.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>

#include <aifffile.h>
#include <apefile.h>
#include <apetag.h>
#include <asfattribute.h>
#include <asffile.h>
#include <asfpicture.h>
#include <asftag.h>
#include <attachedpictureframe.h>
#include <audioproperties.h>
// DSD support needs TagLib 2.x; Ubuntu 24.04 ships 1.13 where these headers/files
// do not exist. The rest of the format list still works without them.
#if __has_include(<dsdifffile.h>)
#include <dsdifffile.h>
#define CADENCE_HAVE_TAGLIB_DSDIFF 1
#endif
#if __has_include(<dsffile.h>)
#include <dsffile.h>
#define CADENCE_HAVE_TAGLIB_DSF 1
#endif
#include <fileref.h>
#include <flacfile.h>
#include <flacpicture.h>
#include <id3v2tag.h>
#include <mp4file.h>
#include <mp4tag.h>
#include <mpcfile.h>
#include <mpegfile.h>
#include <opusfile.h>
#include <tag.h>
#include <tfile.h>
#include <tlist.h>
#include <tpropertymap.h>
#include <vorbisfile.h>
#include <wavfile.h>
#include <wavpackfile.h>
#include <xiphcomment.h>

namespace cadence {

bool isSupportedAudioFile(const std::filesystem::path& file) {
    static constexpr std::array<std::string_view, 16> kExt{".mp3",  ".flac", ".wav", ".aac", ".ogg",  ".oga",
                                                           ".opus", ".m4a",  ".wv",  ".aif", ".aiff", ".wma",
                                                           ".ape",  ".mpc",  ".dsf", ".dff"};
    auto ext = file.extension().string();
    std::ranges::transform(ext, ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::ranges::find(kExt, ext) != kExt.end();
}

namespace {

std::string upperExt(const std::filesystem::path& file) {
    auto ext = file.extension().string();
    if (!ext.empty() && ext[0] == '.')
        ext.erase(0, 1);
    std::ranges::transform(ext, ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (ext == "OGA")
        return "OGG";
    if (ext == "WV")
        return "WV";
    return ext;
}

float parseRgFloat(const TagLib::String& s) {
    if (s.isEmpty())
        return kRgMissing;
    // Values often look like "-6.45 dB" or just "-6.45". The whole remaining token must be
    // numeric: a trailing unit is stripped, trailing garbage is rejected.
    std::string raw = s.to8Bit(true);
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back())))
        raw.pop_back();
    if (raw.size() >= 2 && std::tolower(static_cast<unsigned char>(raw[raw.size() - 2])) == 'd' &&
        std::tolower(static_cast<unsigned char>(raw.back())) == 'b')
        raw.resize(raw.size() - 2);
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back())))
        raw.pop_back();
    char* end = nullptr;
    const float v = std::strtof(raw.c_str(), &end);
    if (end == raw.c_str() || end != raw.c_str() + raw.size() || !std::isfinite(v))
        return kRgMissing;
    return v;
}

/// Opus stores R128 gains as Q7.8 fixed-point dB (1/256 dB) relative to EBU
/// R128 (−23 LUFS). ReplayGain's reference is −18 LUFS, so add +5 dB to store
/// a value that the engine can apply like REPLAYGAIN_TRACK_GAIN.
float parseR128(const TagLib::String& s) {
    if (s.isEmpty())
        return kRgMissing;
    std::string raw = s.to8Bit(true);
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back())))
        raw.pop_back();
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(raw.c_str(), &end, 10);
    if (errno == ERANGE || end == raw.c_str() || end != raw.c_str() + raw.size())
        return kRgMissing;
    return static_cast<float>(static_cast<double>(v) / 256.0) + 5.0F;
}

void applyPropertyMap(TrackRecord& rec, const TagLib::PropertyMap& props) {
    auto first = [&](const char* key) -> TagLib::String {
        const auto it = props.find(key);
        if (it == props.end() || it->second.isEmpty())
            return {};
        return it->second.front();
    };

    if (rec.title.empty()) {
        auto t = first("TITLE");
        if (!t.isEmpty())
            rec.title = t.to8Bit(true);
    }
    if (rec.artist.empty()) {
        auto a = first("ARTIST");
        if (!a.isEmpty())
            rec.artist = a.to8Bit(true);
    }
    if (rec.album.empty()) {
        auto a = first("ALBUM");
        if (!a.isEmpty())
            rec.album = a.to8Bit(true);
    }
    if (rec.genre.empty()) {
        auto g = first("GENRE");
        if (!g.isEmpty())
            rec.genre = g.to8Bit(true);
    }
    if (rec.year == 0) {
        auto y = first("DATE");
        if (y.isEmpty())
            y = first("YEAR");
        if (!y.isEmpty()) {
            const std::string ys = y.to8Bit(true);
            // take first 4 digits
            int yr = 0;
            for (char c : ys) {
                if (c >= '0' && c <= '9') {
                    yr = yr * 10 + (c - '0');
                    if (yr > 999)
                        break;
                } else if (yr > 0)
                    break;
            }
            if (yr >= 1000 && yr <= 2100)
                rec.year = yr;
        }
    }

    if (rec.albumArtist.empty()) {
        auto aa = first("ALBUMARTIST");
        if (aa.isEmpty())
            aa = first("ALBUM ARTIST");
        if (!aa.isEmpty())
            rec.albumArtist = aa.to8Bit(true);
    }
    if (rec.track == 0) {
        auto t = first("TRACKNUMBER");
        if (t.isEmpty())
            t = first("TRACK");
        if (!t.isEmpty()) {
            const std::string ts = t.to8Bit(true);
            char* end = nullptr;
            const long v = std::strtol(ts.c_str(), &end, 10);
            if (end != ts.c_str() && v > 0 && v < 10000)
                rec.track = static_cast<int>(v);
        }
    }
    if (rec.disc == 0) {
        auto d = first("DISCNUMBER");
        if (d.isEmpty())
            d = first("DISC");
        if (!d.isEmpty()) {
            const std::string ds = d.to8Bit(true);
            char* end = nullptr;
            const long v = std::strtol(ds.c_str(), &end, 10);
            if (end != ds.c_str() && v > 0 && v < 1000)
                rec.disc = static_cast<int>(v);
        }
    }
    if (rec.comment.empty()) {
        auto c = first("COMMENT");
        if (!c.isEmpty())
            rec.comment = c.to8Bit(true);
    }

    // ReplayGain – common keys across formats
    if (std::isnan(rec.rgTrackGain))
        rec.rgTrackGain = parseRgFloat(first("REPLAYGAIN_TRACK_GAIN"));
    if (std::isnan(rec.rgTrackPeak))
        rec.rgTrackPeak = parseRgFloat(first("REPLAYGAIN_TRACK_PEAK"));
    if (std::isnan(rec.rgAlbumGain))
        rec.rgAlbumGain = parseRgFloat(first("REPLAYGAIN_ALBUM_GAIN"));
    if (std::isnan(rec.rgAlbumPeak))
        rec.rgAlbumPeak = parseRgFloat(first("REPLAYGAIN_ALBUM_PEAK"));

    // Opus R128 fallback (Q7.8 dB vs −23 LUFS, converted to ReplayGain in parseR128).
    if (std::isnan(rec.rgTrackGain))
        rec.rgTrackGain = parseR128(first("R128_TRACK_GAIN"));
    if (std::isnan(rec.rgAlbumGain))
        rec.rgAlbumGain = parseR128(first("R128_ALBUM_GAIN"));
}

} // namespace

std::optional<TrackRecord> readTrackRecord(const std::filesystem::path& file) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec))
        return std::nullopt;
    std::error_code absEc;
    const auto abs = std::filesystem::absolute(file, absEc);
    if (absEc)
        return std::nullopt;
    TrackRecord rec;
    rec.path = abs.string();
    rec.title = file.stem().string();
    rec.format = upperExt(file);

    TagLib::FileRef ref(file.c_str());
    if (ref.isNull())
        return rec;

    bool hasTagTitle = false;
    if (auto* tag = ref.tag()) {
        if (!tag->title().isEmpty()) {
            rec.title = tag->title().to8Bit(true);
            hasTagTitle = true;
        }
        rec.artist = tag->artist().to8Bit(true);
        rec.album = tag->album().to8Bit(true);
        rec.genre = tag->genre().to8Bit(true);
        if (tag->year() > 0)
            rec.year = static_cast<int>(tag->year());
        if (tag->track() > 0)
            rec.track = static_cast<int>(tag->track());
        if (!tag->comment().isEmpty())
            rec.comment = tag->comment().to8Bit(true);
    }

    if (auto* props = ref.audioProperties()) {
        rec.durationMs = props->lengthInMilliseconds();
        rec.bitrate = props->bitrate();
        rec.sampleRate = props->sampleRate();
        rec.channels = props->channels();
    }

    // PropertyMap covers Xiph, ID3, MP4, etc. in a uniform way. A missing tag title must
    // not hide a format-specific TITLE property; restore the filename as the last fallback.
    if (!hasTagTitle)
        rec.title.clear();
    if (auto* f = ref.file())
        applyPropertyMap(rec, f->properties());
    if (rec.title.empty())
        rec.title = file.stem().string();

    return rec;
}

namespace {
using Bytes = std::vector<unsigned char>;

Bytes toVec(const TagLib::ByteVector& b) {
    return Bytes(b.begin(), b.end());
}

Bytes fromPictures(const TagLib::List<TagLib::FLAC::Picture*>& pictures) {
    if (pictures.isEmpty())
        return {};
    return toVec(pictures.front()->data());
}

Bytes fromApeTag(TagLib::APE::Tag* tag) {
    if (!tag)
        return {};
    const auto& items = tag->itemListMap();
    // TagLib stores APE item keys in upper case.
    const auto it = items.find("COVER ART (FRONT)");
    if (it == items.end())
        return {};
    const auto raw = it->second.binaryData();
    if (raw.isEmpty())
        return {};
    const int end = raw.find('\0');
    if (end >= 0)
        return toVec(raw.mid(static_cast<unsigned int>(end + 1)));
    return toVec(raw);
}

Bytes fromId3v2(TagLib::ID3v2::Tag* id3) {
    if (!id3)
        return {};
    const auto frames = id3->frameListMap()["APIC"];
    if (frames.isEmpty())
        return {};
    if (auto* pic = dynamic_cast<TagLib::ID3v2::AttachedPictureFrame*>(frames.front()))
        return toVec(pic->picture());
    return {};
}
} // namespace

namespace {
constexpr std::array<std::string_view, 12> kFolderCoverNames = {
    "cover.jpg",   "cover.jpeg", "cover.png", "cover.webp", "folder.jpg", "folder.png",
    "folder.jpeg", "front.jpg",  "front.png", "front.jpeg", "album.jpg",  "album.png"};

std::string lowerAscii(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::vector<unsigned char> readFileLimited(const std::filesystem::path& path,
                                           std::uintmax_t maxBytes = 8ull * 1024ull * 1024ull) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size == 0 || size > maxBytes)
        return {};
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    std::vector<unsigned char> out(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
    if (!in)
        return {};
    return out;
}

bool isFolderCoverName(const std::string& lowerName) {
    return std::ranges::find(kFolderCoverNames, std::string_view{lowerName}) != kFolderCoverNames.end();
}

std::vector<unsigned char> readFolderCover(const std::filesystem::path& audioFile) {
    const auto dir = audioFile.parent_path();
    if (dir.empty())
        return {};
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return {};
    for (const auto name : kFolderCoverNames) {
        const auto candidate = dir / std::string(name);
        if (std::filesystem::is_regular_file(candidate, ec)) {
            if (auto bytes = readFileLimited(candidate); !bytes.empty())
                return bytes;
        }
    }
    // Case-insensitive fallback (Cover.JPG from Windows rips).
    ec.clear();
    for (const auto& entry : std::filesystem::directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (ec || !entry.is_regular_file(ec))
            continue;
        if (isFolderCoverName(lowerAscii(entry.path().filename().string()))) {
            if (auto bytes = readFileLimited(entry.path()); !bytes.empty())
                return bytes;
        }
    }
    return {};
}

std::int64_t fileWriteStamp(const std::filesystem::path& path) {
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    if (ec)
        return 0;
    return static_cast<std::int64_t>(t.time_since_epoch().count());
}
} // namespace

std::int64_t coverCacheStamp(const std::filesystem::path& file) {
    std::int64_t stamp = fileWriteStamp(file);
    const auto dir = file.parent_path();
    std::error_code ec;
    if (dir.empty() || !std::filesystem::is_directory(dir, ec))
        return stamp;
    stamp = std::max(stamp, fileWriteStamp(dir));
    for (const auto name : kFolderCoverNames) {
        const auto candidate = dir / std::string(name);
        if (std::filesystem::is_regular_file(candidate, ec))
            stamp = std::max(stamp, fileWriteStamp(candidate));
    }
    // Case-insensitive fallback: Cover.JPG from Windows rips must invalidate the cache too.
    ec.clear();
    for (const auto& entry : std::filesystem::directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (ec || !entry.is_regular_file(ec))
            continue;
        if (isFolderCoverName(lowerAscii(entry.path().filename().string())))
            stamp = std::max(stamp, fileWriteStamp(entry.path()));
    }
    return stamp;
}

std::vector<unsigned char> readCoverBytes(const std::filesystem::path& file) {
    // Format-specific extraction works with TagLib 1.13 as well as 2.x.
    TagLib::FileRef ref(file.c_str());
    if (ref.isNull() || !ref.file())
        return readFolderCover(file);
    TagLib::File* f = ref.file();

    if (auto* mpeg = dynamic_cast<TagLib::MPEG::File*>(f)) {
        if (auto bytes = fromId3v2(mpeg->ID3v2Tag()); !bytes.empty())
            return bytes;
    } else if (auto* flac = dynamic_cast<TagLib::FLAC::File*>(f)) {
        if (auto bytes = fromPictures(flac->pictureList()); !bytes.empty())
            return bytes;
    } else if (auto* mp4 = dynamic_cast<TagLib::MP4::File*>(f)) {
        if (auto* tag = mp4->tag()) {
            const auto items = tag->itemMap();
            const auto it = items.find("covr");
            if (it != items.end()) {
                const auto covers = it->second.toCoverArtList();
                if (!covers.isEmpty())
                    return toVec(covers.front().data());
            }
        }
    } else if (auto* vorbis = dynamic_cast<TagLib::Ogg::Vorbis::File*>(f)) {
        if (auto* xiph = vorbis->tag()) {
            if (auto bytes = fromPictures(xiph->pictureList()); !bytes.empty())
                return bytes;
        }
    } else if (auto* opus = dynamic_cast<TagLib::Ogg::Opus::File*>(f)) {
        if (auto* xiph = opus->tag()) {
            if (auto bytes = fromPictures(xiph->pictureList()); !bytes.empty())
                return bytes;
        }
    } else if (auto* wav = dynamic_cast<TagLib::RIFF::WAV::File*>(f)) {
        if (wav->hasID3v2Tag()) {
            if (auto bytes = fromId3v2(wav->ID3v2Tag()); !bytes.empty())
                return bytes;
        }
    } else if (auto* aiff = dynamic_cast<TagLib::RIFF::AIFF::File*>(f)) {
        if (auto bytes = fromId3v2(aiff->tag()); !bytes.empty())
            return bytes;
#ifdef CADENCE_HAVE_TAGLIB_DSF
    } else if (auto* dsf = dynamic_cast<TagLib::DSF::File*>(f)) {
        if (auto bytes = fromId3v2(dsf->tag()); !bytes.empty())
            return bytes;
#endif
#ifdef CADENCE_HAVE_TAGLIB_DSDIFF
    } else if (auto* dsdiff = dynamic_cast<TagLib::DSDIFF::File*>(f)) {
        if (dsdiff->hasID3v2Tag()) {
            if (auto bytes = fromId3v2(dsdiff->ID3v2Tag()); !bytes.empty())
                return bytes;
        }
#endif
    } else if (auto* asf = dynamic_cast<TagLib::ASF::File*>(f)) {
        if (auto* tag = dynamic_cast<TagLib::ASF::Tag*>(asf->tag())) {
            const auto attrs = tag->attribute("WM/Picture");
            for (const auto& attr : attrs) {
                if (auto bytes = toVec(attr.toPicture().picture()); !bytes.empty())
                    return bytes;
            }
        }
    } else if (auto* ape = dynamic_cast<TagLib::APE::File*>(f)) {
        if (auto bytes = fromApeTag(ape->APETag()); !bytes.empty())
            return bytes;
    } else if (auto* mpc = dynamic_cast<TagLib::MPC::File*>(f)) {
        if (auto bytes = fromApeTag(mpc->APETag()); !bytes.empty())
            return bytes;
    } else if (auto* wv = dynamic_cast<TagLib::WavPack::File*>(f)) {
        if (auto bytes = fromApeTag(wv->APETag()); !bytes.empty())
            return bytes;
    }
    return readFolderCover(file);
}

namespace {

TagLib::String toTl(const std::string& s) {
    return TagLib::String(s, TagLib::String::UTF8);
}

void setProp(TagLib::PropertyMap& props, const char* key, const std::string& value) {
    if (value.empty())
        props.erase(key);
    else
        props[key] = TagLib::StringList(toTl(value));
}

void setPropInt(TagLib::PropertyMap& props, const char* key, int value) {
    if (value <= 0)
        props.erase(key);
    else
        props[key] = TagLib::StringList(TagLib::String::number(value));
}

void writeId3Cover(TagLib::ID3v2::Tag* id3, TagEditFields::CoverAction action, const TagLib::ByteVector& data,
                   const std::string& mime) {
    id3->removeFrames("APIC");
    if (action == TagEditFields::CoverAction::Replace && !data.isEmpty()) {
        auto* frame = new TagLib::ID3v2::AttachedPictureFrame;
        frame->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
        frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
        frame->setPicture(data);
        id3->addFrame(frame);
    }
}

void writeApeCover(TagLib::APE::Tag* tag, TagEditFields::CoverAction action, const TagLib::ByteVector& data,
                   const std::string& mime) {
    static constexpr const char* kKey = "COVER ART (FRONT)";
    tag->removeItem(kKey);
    if (action != TagEditFields::CoverAction::Replace || data.isEmpty())
        return;
    const std::string name = mime.find("png") != std::string::npos ? "cover.png" : "cover.jpg";
    TagLib::ByteVector payload(name.c_str(), static_cast<unsigned int>(name.size()));
    payload.append('\0');
    payload.append(data);
    tag->setData(kKey, payload);
}

bool writeCoverToFile(TagLib::File* f, TagEditFields::CoverAction action,
                      const std::vector<unsigned char>& bytes, const std::string& mime) {
    if (action == TagEditFields::CoverAction::Keep)
        return true;

    const TagLib::ByteVector data(reinterpret_cast<const char*>(bytes.data()),
                                  static_cast<unsigned int>(bytes.size()));

    if (auto* mpeg = dynamic_cast<TagLib::MPEG::File*>(f)) {
        auto* id3 = mpeg->ID3v2Tag(true);
        if (!id3)
            return false;
        writeId3Cover(id3, action, data, mime);
        return true;
    }
    if (auto* flac = dynamic_cast<TagLib::FLAC::File*>(f)) {
        flac->removePictures();
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            auto* pic = new TagLib::FLAC::Picture;
            pic->setType(TagLib::FLAC::Picture::FrontCover);
            pic->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            pic->setData(data);
            flac->addPicture(pic);
        }
        return true;
    }
    if (auto* mp4 = dynamic_cast<TagLib::MP4::File*>(f)) {
        auto* tag = mp4->tag();
        if (!tag)
            return false;
        if (action == TagEditFields::CoverAction::Remove || bytes.empty()) {
            tag->removeItem("covr");
        } else {
            TagLib::MP4::CoverArt::Format fmt = TagLib::MP4::CoverArt::JPEG;
            if (mime.find("png") != std::string::npos)
                fmt = TagLib::MP4::CoverArt::PNG;
            TagLib::MP4::CoverArt cover(fmt, data);
            TagLib::MP4::CoverArtList list;
            list.append(cover);
            tag->setItem("covr", TagLib::MP4::Item(list));
        }
        return true;
    }
    if (auto* vorbis = dynamic_cast<TagLib::Ogg::Vorbis::File*>(f)) {
        auto* xiph = vorbis->tag();
        if (!xiph)
            return false;
        xiph->removeAllPictures();
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            auto* pic = new TagLib::FLAC::Picture;
            pic->setType(TagLib::FLAC::Picture::FrontCover);
            pic->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            pic->setData(data);
            xiph->addPicture(pic);
        }
        return true;
    }
    if (auto* opus = dynamic_cast<TagLib::Ogg::Opus::File*>(f)) {
        auto* xiph = opus->tag();
        if (!xiph)
            return false;
        xiph->removeAllPictures();
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            auto* pic = new TagLib::FLAC::Picture;
            pic->setType(TagLib::FLAC::Picture::FrontCover);
            pic->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            pic->setData(data);
            xiph->addPicture(pic);
        }
        return true;
    }
    // WAV: the ID3v2 tag pointer always exists; File::save() writes the chunk, so a cover can be
    // embedded even when the file had no ID3v2 tag before.
    if (auto* wav = dynamic_cast<TagLib::RIFF::WAV::File*>(f)) {
        auto* id3 = wav->ID3v2Tag();
        if (!id3)
            return action == TagEditFields::CoverAction::Remove; // nothing to remove is ok
        writeId3Cover(id3, action, data, mime);
        return true;
    }
    if (auto* aiff = dynamic_cast<TagLib::RIFF::AIFF::File*>(f)) {
        auto* id3 = aiff->tag();
        if (!id3)
            return false;
        writeId3Cover(id3, action, data, mime);
        return true;
    }
#ifdef CADENCE_HAVE_TAGLIB_DSF
    if (auto* dsf = dynamic_cast<TagLib::DSF::File*>(f)) {
        auto* id3 = dsf->tag();
        if (!id3)
            return false;
        writeId3Cover(id3, action, data, mime);
        return true;
    }
#endif
#ifdef CADENCE_HAVE_TAGLIB_DSDIFF
    if (auto* dsdiff = dynamic_cast<TagLib::DSDIFF::File*>(f)) {
        if (action == TagEditFields::CoverAction::Remove && !dsdiff->hasID3v2Tag())
            return true;
        auto* id3 = dsdiff->ID3v2Tag(true);
        if (!id3)
            return false;
        writeId3Cover(id3, action, data, mime);
        return true;
    }
#endif
    if (auto* asf = dynamic_cast<TagLib::ASF::File*>(f)) {
        auto* tag = dynamic_cast<TagLib::ASF::Tag*>(asf->tag());
        if (!tag)
            return false;
        tag->removeItem("WM/Picture");
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            TagLib::ASF::Picture pic;
            pic.setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            pic.setType(TagLib::ASF::Picture::FrontCover);
            pic.setPicture(data);
            tag->setAttribute("WM/Picture", TagLib::ASF::Attribute(pic));
        }
        return true;
    }
    if (auto* ape = dynamic_cast<TagLib::APE::File*>(f)) {
        auto* tag = ape->APETag(true);
        if (!tag)
            return false;
        writeApeCover(tag, action, data, mime);
        return true;
    }
    if (auto* mpc = dynamic_cast<TagLib::MPC::File*>(f)) {
        auto* tag = mpc->APETag(true);
        if (!tag)
            return false;
        writeApeCover(tag, action, data, mime);
        return true;
    }
    if (auto* wv = dynamic_cast<TagLib::WavPack::File*>(f)) {
        auto* tag = wv->APETag(true);
        if (!tag)
            return false;
        writeApeCover(tag, action, data, mime);
        return true;
    }
    return false;
}

std::filesystem::path tempPathFor(const std::filesystem::path& file) {
    static std::atomic<unsigned> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    // Hidden sibling with a short name and the original extension, so TagLib still detects
    // the format without exceeding NAME_MAX for long original names.
    std::string ext = file.extension().string();
    if (ext.size() > 16)
        ext.clear();
    return file.parent_path() / (".cadence-tmp-" + std::to_string(stamp) + "-" +
                                 std::to_string(counter.fetch_add(1, std::memory_order_relaxed)) + ext);
}

} // namespace

std::expected<void, TagWriteError> writeTrackTags(const std::filesystem::path& file,
                                                  const TagEditFields& fields) {
    std::error_code ec;
    // Edit the target of a symlink, not the link itself: renaming over `file` would otherwise
    // replace the symlink with a regular copy and leave the linked file untouched.
    auto target = file;
    if (std::filesystem::is_symlink(file, ec)) {
        if (ec)
            return std::unexpected(TagWriteError{TagWriteErrorCode::NotFound, file.string()});
        target = std::filesystem::canonical(file, ec);
        if (ec)
            return std::unexpected(TagWriteError{TagWriteErrorCode::NotFound, file.string()});
    }
    if (!std::filesystem::is_regular_file(target, ec))
        return std::unexpected(TagWriteError{TagWriteErrorCode::NotFound, file.string()});

    // Work on a copy in the same folder and rename it over the original at the end: a crash,
    // power loss or full disk while TagLib rewrites the file leaves the original intact.
    const auto tmp = tempPathFor(target);
    std::error_code copyEc;
    std::filesystem::copy_file(target, tmp, std::filesystem::copy_options::overwrite_existing, copyEc);
    if (copyEc) {
        std::error_code rmEc;
        std::filesystem::remove(tmp, rmEc);
        return std::unexpected(TagWriteError{TagWriteErrorCode::TempFailed, file.string()});
    }
    const auto perms = std::filesystem::status(target, copyEc).permissions();
    if (!copyEc)
        std::filesystem::permissions(tmp, perms, copyEc);
    auto cleanup = [&tmp] {
        std::error_code rmEc;
        std::filesystem::remove(tmp, rmEc);
    };

    {
        TagLib::FileRef ref(tmp.c_str());
        if (ref.isNull() || !ref.file()) {
            cleanup();
            return std::unexpected(TagWriteError{TagWriteErrorCode::OpenFailed, file.string()});
        }

        TagLib::File* f = ref.file();
        TagLib::PropertyMap props = f->properties();

        if (fields.title)
            setProp(props, "TITLE", *fields.title);
        if (fields.artist)
            setProp(props, "ARTIST", *fields.artist);
        if (fields.album)
            setProp(props, "ALBUM", *fields.album);
        if (fields.albumArtist)
            setProp(props, "ALBUMARTIST", *fields.albumArtist);
        if (fields.genre)
            setProp(props, "GENRE", *fields.genre);
        if (fields.year)
            setPropInt(props, "DATE", *fields.year);
        if (fields.track)
            setPropInt(props, "TRACKNUMBER", *fields.track);
        if (fields.disc)
            setPropInt(props, "DISCNUMBER", *fields.disc);
        if (fields.comment)
            setProp(props, "COMMENT", *fields.comment);

        // Also keep the classic Tag interface in sync for broadest compatibility.
        if (auto* tag = ref.tag()) {
            if (fields.title)
                tag->setTitle(toTl(*fields.title));
            if (fields.artist)
                tag->setArtist(toTl(*fields.artist));
            if (fields.album)
                tag->setAlbum(toTl(*fields.album));
            if (fields.genre)
                tag->setGenre(toTl(*fields.genre));
            if (fields.year)
                tag->setYear(*fields.year > 0 ? static_cast<unsigned int>(*fields.year) : 0);
            if (fields.track)
                tag->setTrack(*fields.track > 0 ? static_cast<unsigned int>(*fields.track) : 0);
            if (fields.comment)
                tag->setComment(toTl(*fields.comment));
        }

        const auto unresolved = f->setProperties(props);
        if (!unresolved.isEmpty()) {
            // Some keys may be unsupported for this format; not fatal.
        }

        if (!writeCoverToFile(f, fields.coverAction, fields.coverBytes, fields.coverMime)) {
            cleanup();
            return std::unexpected(TagWriteError{TagWriteErrorCode::CoverFailed, file.string()});
        }

        if (!ref.save()) {
            cleanup();
            return std::unexpected(TagWriteError{TagWriteErrorCode::SaveFailed, file.string()});
        }
    }

    std::error_code renameEc;
    std::filesystem::rename(tmp, target, renameEc);
    if (renameEc) {
        cleanup();
        return std::unexpected(TagWriteError{TagWriteErrorCode::SaveFailed, file.string()});
    }
    return {};
}

} // namespace cadence
