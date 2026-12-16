#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QVector>
#include <optional>

namespace prompter::txt {
constexpr int MaxTextUnits=1000000;
constexpr qsizetype MaxFileBytes=64ll*1024*1024;
// Portable value model only. No QTextDocument, paths, I/O, or renderer.
// Every JSON property is allowlisted and validated by the codec.
struct CharacterRun { int start=0,length=0; QJsonObject style; };
struct Paragraph { int index=0; QJsonObject style; };
struct Script {
    QString text;
    std::optional<QJsonObject> settings;
    QVector<CharacterRun> characterRuns;
    QVector<Paragraph> paragraphs;
};
// Never guess a Korean encoding from invalid UTF-8; caller selects explicitly.
enum class TextEncoding { Unicode, CP949, EUCKR };
// Geometry codec is opt-in until the live controller preserves all fields.
enum class OutputSchema { Classic, Geometry };
enum class Kind { Error, Plain, Native, EditedBody, LegacyNeedsConversion, LegacyConverted };
struct DecodeResult {
    Kind kind=Kind::Error;
    Script script;
    QString diagnostic;
    bool ok() const {return kind==Kind::Plain||kind==Kind::Native||kind==Kind::EditedBody||kind==Kind::LegacyConverted;}
};
struct EncodeResult {
    QByteArray bytes;
    QString diagnostic;
    bool ok() const{return diagnostic.isEmpty();}
};
// Shared inert JSON parser with duplicate decoded-key and depth guards.
// Unicode encoding only; callers enforce their narrower file size bound.
bool readStrictJsonObject(const QByteArray &bytes,QJsonObject &out,QString &diagnostic);
// Reuse the pinned v1.2.7 document settings migration for legacy presets.
bool convertLegacyPresetSettings(const QJsonObject &config,QJsonObject &out,QStringList &warnings);
QString header();
QString footer();
QJsonObject defaultSettings(OutputSchema schema=OutputSchema::Classic);
DecodeResult decode(const QByteArray &bytes,bool forcePlain=false,TextEncoding encoding=TextEncoding::Unicode,OutputSchema schema=OutputSchema::Classic);
// Explicit legacy conversion, separate from native routing. Does not mutate files.
DecodeResult importLegacy(const QByteArray &bytes,TextEncoding encoding=TextEncoding::Unicode,OutputSchema schema=OutputSchema::Classic);
EncodeResult encode(const Script &script,bool includeSettings,OutputSchema schema=OutputSchema::Classic);
// External human-editable v3 codec. Explicit opt-in until live file integration.
EncodeResult encodeEditable(const Script &script);
DecodeResult decodeEditable(const QByteArray &bytes);
// User-file routing only; canonical internal decoder stays unchanged.
DecodeResult decodeExternal(const QByteArray &bytes,bool forcePlain=false,TextEncoding encoding=TextEncoding::Unicode,OutputSchema schema=OutputSchema::Classic);

}
