#include "engine_errors.hpp"

#include <QCoreApplication>

namespace cadence {

// The context is the fully qualified class name of the former PlayerController member: Qt uses
// that for namespaced QObjects, and lupdate writes exactly that into the catalogue.
//
// Every call passes the source text as a literal. A helper that takes the string as a parameter
// would be invisible to lupdate and the texts would silently disappear from the catalogue.
QString describeEngineError(EngineError code, const QString& detail) {
    QString message;
    switch (code) {
    case EngineError::CommandQueueFull:
        message = QCoreApplication::translate(
            "cadence::PlayerController", "Der Player ist ausgelastet – der Befehl wurde nicht ausgeführt.");
        break;
    case EngineError::AudioBackendUnavailable:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Audio-Ausgabe ist auf diesem System nicht verfügbar.");
        break;
    case EngineError::OutputDeviceOpen:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Das Ausgabegerät konnte nicht geöffnet werden.");
        break;
    case EngineError::OutputDeviceStart:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Die Ausgabe konnte nicht gestartet werden.");
        break;
    case EngineError::DeviceLost:
        message = QCoreApplication::translate(
            "cadence::PlayerController", "Das Ausgabegerät wurde getrennt – die Ausgabe wird neu gestartet.");
        break;
    case EngineError::DeviceStalled:
        message = QCoreApplication::translate(
            "cadence::PlayerController", "Das Audio-Gerät reagiert nicht – die Ausgabe wird neu gestartet.");
        break;
    case EngineError::DecodeOpen:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Die Datei konnte nicht geöffnet werden.");
        break;
    case EngineError::DecodeStreamInfo:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Die Datei enthält keine lesbaren Audio-Informationen.");
        break;
    case EngineError::NoAudioStream:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Die Datei enthält keinen Audio-Stream.");
        break;
    case EngineError::CodecInit:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Der Audio-Codec konnte nicht initialisiert werden.");
        break;
    case EngineError::ResamplerInit:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Die Abtastrate konnte nicht umgerechnet werden.");
        break;
    case EngineError::ReadError:
        message = QCoreApplication::translate("cadence::PlayerController",
                                              "Beim Lesen der Audiodaten ist ein Fehler aufgetreten.");
        break;
    case EngineError::DemuxerStall:
        message =
            QCoreApplication::translate("cadence::PlayerController", "Die Datei liefert keine Daten mehr.");
        break;
    case EngineError::None:
        message = QCoreApplication::translate("cadence::PlayerController", "Unbekannter Wiedergabefehler.");
        break;
    }
    if (!detail.isEmpty())
        message += QStringLiteral(" (%1)").arg(detail);
    return message;
}

} // namespace cadence
