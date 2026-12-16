#pragma once
#include "script_file.hpp"
#include <QJsonObject>
#include <QString>
#include <QVector>

namespace prompter::preset {
constexpr int MaxPresets=128;
constexpr qsizetype MaxCatalogBytes=2ll*1024*1024;
// Device-independent document defaults plus local operating preferences.
// Never stores script text, character runs, monitor identity, paths or
// playback position/running state. Shortcut integration follows controller.
struct Environment {
    int speed=10,zoom=100;
    bool follow=true,mirrorX=false,mirrorY=false,enter=false,showMarkers=false;
    bool valid()const;
    QJsonObject json()const;
    static bool fromJson(const QJsonObject &value,Environment &out);
};
struct Value {
    QJsonObject settings=txt::defaultSettings(txt::OutputSchema::Geometry);
    Environment environment;
    // Optional same-platform shortcut snapshot; absent in 07-02A catalogs.
    // Structural validation here, actual OS key/collision validation in Lab.
    QJsonObject localShortcuts;
    bool valid()const;
    QJsonObject json()const;
    static bool fromJson(const QJsonObject &value,Value &out);
};
struct Entry {QString name;Value value;};
// Names are NFC, trimmed and case-fold unique. Default refers to an exact
// existing name, never to a position in the list. Empty means factory defaults.
struct Catalog {
    QVector<Entry> entries;
    QString defaultName;
    bool valid()const;
    int indexOf(const QString &name)const;
    bool add(const QString &name,const Value &value);
    bool replace(const QString &name,const Value &value);
    bool rename(const QString &name,const QString &newName);
    bool duplicate(const QString &name,const QString &newName);
    bool remove(const QString &name);
    bool setDefault(const QString &name);
};
QString normalizeName(const QString &name);
bool validName(const QString &name);
txt::EncodeResult encodeCatalog(const Catalog &catalog);
bool decodeCatalog(const QByteArray &bytes,Catalog &out,QString &diagnostic);
// Single portable preset, distinct from script TXT and internal catalog.
// UTF-8 header + readable JSON, versioned, never includes local shortcuts.
constexpr qsizetype MaxPortableBytes=64*1024;
txt::EncodeResult encodePortable(const Entry &entry);
struct PortableRead {
    Entry entry;
    QString diagnostic;
    QStringList warnings;
    bool legacy=false;
    bool ok()const{return diagnostic.isEmpty()&&validName(entry.name)&&entry.value.valid();}
};
// Supports native TXT or the pinned v1.2.7 single JSON export. Never applies
// anything to the live document or changes default/catalog references.
PortableRead decodePortable(const QByteArray &bytes);
struct Read {
    txt::FileStamp stamp;
    Catalog catalog;
    QString diagnostic;
    bool ok()const{return stamp.state!=txt::FileState::Error&&diagnostic.isEmpty();}
};
// App-owned path, not a user script destination. Missing initializes empty;
// invalid/corrupt data is never treated as missing or overwritten.
// Lock serializes cooperating writers; stamp guards stale dialog snapshots.
Read readCatalog(const QString &path);
txt::FileWrite writeCatalog(const Read &observed,const Catalog &candidate);
}
