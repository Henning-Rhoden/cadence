#include "metadata.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>

#include <attachedpictureframe.h>
#include <audioproperties.h>
#include <fileref.h>
#include <flacfile.h>
#include <flacpicture.h>
#include <id3v2tag.h>
#include <mp4file.h>
#include <mp4tag.h>
#include <mpegfile.h>
#include <opusfile.h>
#include <tag.h>
#include <tfile.h>
#include <tlist.h>
#include <tpropertymap.h>
#include <vorbisfile.h>
#include <wavfile.h>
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
    if (ext == "OPUS" || ext == "OGA")
        return "OPUS";
    if (ext == "M4A" || ext == "AAC")
        return ext == "M4A" ? "M4A" : "AAC";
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
    if (raw.size() >= 2 && (raw.ends_with("dB") || raw.ends_with("db")))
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
    const long v = std::strtol(raw.c_str(), &end, 10);
    if (end == raw.c_str() || end != raw.c_str() + raw.size())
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

    if (auto* tag = ref.tag()) {
        if (!tag->title().isEmpty())
            rec.title = tag->title().to8Bit(true);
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

    // PropertyMap covers Xiph, ID3, MP4, etc. in a uniform way
    if (auto* f = ref.file())
        applyPropertyMap(rec, f->properties());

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
        id3->removeFrames("APIC");
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            auto* frame = new TagLib::ID3v2::AttachedPictureFrame;
            frame->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
            frame->setPicture(data);
            id3->addFrame(frame);
        }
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
        id3->removeFrames("APIC");
        if (action == TagEditFields::CoverAction::Replace && !bytes.empty()) {
            auto* frame = new TagLib::ID3v2::AttachedPictureFrame;
            frame->setMimeType(toTl(mime.empty() ? "image/jpeg" : mime));
            frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
            frame->setPicture(data);
            id3->addFrame(frame);
        }
        return true;
    }
    return action == TagEditFields::CoverAction::Remove;
}

} // namespace

std::expected<void, TagWriteError> writeTrackTags(const std::filesystem::path& file,
                                                  const TagEditFields& fields) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec))
        return std::unexpected(TagWriteError{TagWriteErrorCode::NotFound, file.string()});

    TagLib::FileRef ref(file.c_str());
    if (ref.isNull() || !ref.file())
        return std::unexpected(TagWriteError{TagWriteErrorCode::OpenFailed, file.string()});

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

    if (!writeCoverToFile(f, fields.coverAction, fields.coverBytes, fields.coverMime))
        return std::unexpected(TagWriteError{TagWriteErrorCode::CoverFailed, file.string()});

    if (!ref.save())
        return std::unexpected(TagWriteError{TagWriteErrorCode::SaveFailed, file.string()});

    return {};
}

} // namespace cadence
