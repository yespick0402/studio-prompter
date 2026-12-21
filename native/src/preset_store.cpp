#include "preset_store.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QFileInfo>
#include <cmath>
#include <QSet>
#include <utility>

namespace prompter::preset {
namespace {
bool integer(const QJsonValue &v,int lo,int hi){
    if(!v.isDouble())return false;
    const double d=v.toDouble();return std::isfinite(d)&&d>=lo&&d<=hi&&std::floor(d)==d;
}
txt::FileWrite refused(const QString &why,txt::WriteStatus status=txt::WriteStatus::Error){
    txt::FileWrite r;r.status=status;r.diagnostic=why;return r;
}
}
bool Environment::valid()const{return speed>=0&&speed<=100&&zoom>=50&&zoom<=200;}
QJsonObject Environment::json()const{
    return {{"speed",speed},{"zoom",zoom},{"follow",follow},{"mirrorX",mirrorX},{"mirrorY",mirrorY},{"enter",enter},{"showMarkers",showMarkers}};
}
bool Environment::fromJson(const QJsonObject &o,Environment &out){
    if(o.size()!=7||!integer(o.value("speed"),0,100)||!integer(o.value("zoom"),50,200))return false;
    for(auto k:{"follow","mirrorX","mirrorY","enter","showMarkers"})if(!o.value(k).isBool())return false;
    Environment e;e.speed=o.value("speed").toInt();e.zoom=o.value("zoom").toInt();
    e.follow=o.value("follow").toBool();e.mirrorX=o.value("mirrorX").toBool();e.mirrorY=o.value("mirrorY").toBool();
    e.enter=o.value("enter").toBool();e.showMarkers=o.value("showMarkers").toBool();out=e;return true;
}
static bool validLocalShortcuts(const QJsonObject &o){
    if(o.isEmpty())return true; // old internal catalogs and portable values
    if(o.size()!=3||!o.value("platform").isString()||
       (o.value("platform").toString()!="windows"&&o.value("platform").toString()!="macos"&&o.value("platform").toString()!="other"))return false;
    const auto validList=[](const QJsonValue &v,int count){
        if(!v.isArray()||v.toArray().size()!=count)return false;
        for(const auto &item:v.toArray()){
            if(!item.isString()||item.toString().isEmpty()||item.toString().size()>128)return false;
            for(auto c:item.toString())if(c.category()==QChar::Other_Control)return false;
        }
        return true;
    };
    return (validList(o.value("operator"),13)||validList(o.value("operator"),14)||validList(o.value("operator"),18))&&
        (validList(o.value("edit"),11)||validList(o.value("edit"),15));
}
bool Value::valid()const{
    if(!environment.valid()||!validLocalShortcuts(localShortcuts))return false;
    // Use the production portable script settings validator, with no body
    // and no positional runs. Avoid a second divergent style schema.
    txt::Script script;script.settings=settings;
    return txt::encode(script,true,txt::OutputSchema::Geometry).ok();
}
QJsonObject Value::json()const{
    QJsonObject o{{"settings",settings},{"environment",environment.json()}};
    if(!localShortcuts.isEmpty())o.insert("localShortcuts",localShortcuts);
    return o;
}
bool Value::fromJson(const QJsonObject &o,Value &out){
    const bool hasKeys=o.contains("localShortcuts");
    if(o.size()!=(hasKeys?3:2)||!o.value("settings").isObject()||!o.value("environment").isObject()||
       (hasKeys&&(!o.value("localShortcuts").isObject()||o.value("localShortcuts").toObject().isEmpty())))return false;
    Value v;v.settings=o.value("settings").toObject();
    if(hasKeys)v.localShortcuts=o.value("localShortcuts").toObject();
    if(!Environment::fromJson(o.value("environment").toObject(),v.environment)||!v.valid())return false;
    out=v;return true;
}
QString normalizeName(const QString &name){return name.trimmed().normalized(QString::NormalizationForm_C);}
bool validName(const QString &name){
    if(name.isEmpty()||name.size()>80||name!=normalizeName(name))return false;
    for(auto c:name){
        const auto u=c.unicode();
        if(u<32||u==127||c.category()==QChar::Other_Control||c.category()==QChar::Other_Format||
            c.category()==QChar::Separator_Line||c.category()==QChar::Separator_Paragraph)return false;
    }
    // UTF-8 roundtrip rejects unpaired surrogate code units.
    return QString::fromUtf8(name.toUtf8())==name;
}
int Catalog::indexOf(const QString &name)const{
    const auto key=normalizeName(name).toCaseFolded();
    for(int i=0;i<entries.size();++i)if(entries[i].name.toCaseFolded()==key)return i;
    return -1;
}
bool Catalog::valid()const{
    if(entries.size()>MaxPresets)return false;
    for(int i=0;i<entries.size();++i){
        const auto &e=entries[i];if(!validName(e.name)||!e.value.valid()||indexOf(e.name)!=i)return false;
    }
    if(defaultName.isEmpty())return true;
    const int i=indexOf(defaultName);return i>=0&&entries[i].name==defaultName;
}
bool Catalog::add(const QString &name,const Value &value){
    const auto n=normalizeName(name);
    if(!validName(n)||indexOf(n)>=0||entries.size()>=MaxPresets||!value.valid())return false;
    entries.append(Entry{n,value});return true;
}
bool Catalog::replace(const QString &name,const Value &value){
    const int i=indexOf(name);if(i<0||!value.valid())return false;
    entries[i].value=value;return true;
}
bool Catalog::rename(const QString &name,const QString &newName){
    const int i=indexOf(name);const auto n=normalizeName(newName);const int existing=indexOf(n);
    if(i<0||!validName(n)||(existing>=0&&existing!=i))return false;
    if(defaultName==entries[i].name)defaultName=n;
    entries[i].name=n;return true;
}
bool Catalog::duplicate(const QString &name,const QString &newName){
    const int i=indexOf(name);if(i<0)return false;
    const auto value=entries[i].value;return add(newName,value);
}
bool Catalog::remove(const QString &name){
    const int i=indexOf(name);if(i<0)return false;
    if(defaultName==entries[i].name)defaultName.clear();
    entries.removeAt(i);return true;
}
bool Catalog::setDefault(const QString &name){
    if(name.isEmpty()){defaultName.clear();return true;}
    const int i=indexOf(name);if(i<0)return false;
    defaultName=entries[i].name;return true;
}
txt::EncodeResult encodeCatalog(const Catalog &c){
    if(!c.valid())return {{},QStringLiteral("invalid preset catalog")};
    QJsonArray a;for(const auto &e:c.entries)a.append(QJsonObject{{"name",e.name},{"value",e.value.json()}});
    const auto bytes=QJsonDocument(QJsonObject{{"format","studio-prompter-presets"},{"version",1},{"default",c.defaultName},{"entries",a}}).toJson(QJsonDocument::Compact);
    if(bytes.size()>MaxCatalogBytes)return {{},QStringLiteral("preset catalog exceeds limit")};
    return {bytes,{}};
}
bool decodeCatalog(const QByteArray &bytes,Catalog &out,QString &why){
    auto fail=[&](const QString &s){why=s;return false;};
    if(bytes.isEmpty()||bytes.size()>MaxCatalogBytes)return fail(QStringLiteral("invalid preset catalog size"));
    QJsonParseError error;const auto d=QJsonDocument::fromJson(bytes,&error);
    // Internal catalog only: canonical compact JSON is intentional, so
    // duplicate decoded keys and noncanonical data fail closed. Editable
    // portable TXT is a separate upcoming format.
    if(error.error!=QJsonParseError::NoError||!d.isObject()||d.toJson(QJsonDocument::Compact)!=bytes)
        return fail(QStringLiteral("invalid or noncanonical preset catalog"));
    const auto o=d.object();
    if(o.size()!=4||o.value("format").toString()!=QStringLiteral("studio-prompter-presets")||
       !integer(o.value("version"),1,1)||!o.value("default").isString()||!o.value("entries").isArray())
        return fail(QStringLiteral("unsupported preset catalog"));
    const auto array=o.value("entries").toArray();
    if(array.size()>MaxPresets)return fail(QStringLiteral("too many presets"));
    Catalog c;c.defaultName=o.value("default").toString();
    for(const auto &item:array){
        if(!item.isObject())return fail(QStringLiteral("invalid preset entry"));
        const auto e=item.toObject();Value v;
        if(e.size()!=2||!e.value("name").isString()||!validName(e.value("name").toString())||
           !e.value("value").isObject()||!Value::fromJson(e.value("value").toObject(),v)||
           !c.add(e.value("name").toString(),v))return fail(QStringLiteral("invalid or duplicate preset"));
    }
    if(!c.valid())return fail(QStringLiteral("invalid default preset reference"));
    out=std::move(c);why.clear();return true;
}
namespace {
constexpr char PortableHeader[]="STUDIO PROMPTER PRO 2.0 PRESET";
PortableRead portableFailure(const QString &why){PortableRead result;result.diagnostic=why;return result;}
PortableRead decodeLegacyPreset(const QJsonObject &root){
    if(root.size()!=4||root.value("format")!="studio-prompter-preset"||
        !integer(root.value("version"),1,1)||!root.value("name").isString()||!root.value("settings").isObject())
        return portableFailure(QStringLiteral("unsupported v1.2.7 preset envelope"));
    const auto name=normalizeName(root.value("name").toString());
    if(!validName(name))return portableFailure(QStringLiteral("invalid legacy preset name"));
    auto config=root.value("settings").toObject();
    // Only keys actually emitted by serializeSelectedPreset/sanitizePresetSettings
    // at main 65b6b95e92f4c5094dcdb32f22959ffa83f81365 are recognized.
    static const QSet<QString> documentKeys{"fontFamily","fontWeight","fontSize","letterSpacing","lineHeight","paraGap","textColor","bgColor","textAlign",
        "padLeft","padRight","padTop","padBottom","startOffsetPct","endMode","canvasWidth","canvasHeight","leadEnabled","leadPos","leadThickness","leadColor","leadOpacity"};
    static const QSet<QString> environmentKeys{"flipX","flipY","hideCueOnOutput","showEnterInPreview","targetSpeed"};
    static const QSet<QString> unsupportedKeys{"startBroadcastFullscreen","syncEditorCaretToPreview","speedStep","dampingSec","jumpLines",
        "allowMouseControlWhilePlaying","pastePlainText","hotkeys"};
    QJsonObject document;PortableRead out;out.legacy=true;out.entry.name=name;
    auto &v=out.entry.value;
    for(auto it=config.cbegin();it!=config.cend();++it){
        const auto k=it.key();const auto value=it.value();
        if(documentKeys.contains(k))document.insert(k,value);
        else if(environmentKeys.contains(k)){
            if(k=="targetSpeed"){
                if(!value.isDouble()||!std::isfinite(value.toDouble())||value.toDouble()<-100||value.toDouble()>100)
                    return portableFailure(QStringLiteral("invalid legacy speed"));
                if(value.toDouble()<0){v.environment.speed=0;out.warnings.append(QStringLiteral("legacy reverse speed reset to zero for safety"));}
                else {v.environment.speed=int(std::round(value.toDouble()));
                    out.warnings.append(QStringLiteral("legacy speed converted to native scale; physical scrolling speed may differ"));}
            }else{
                if(!value.isBool())return portableFailure(QStringLiteral("invalid legacy boolean: ")+k);
                if(k=="flipX")v.environment.mirrorX=value.toBool();
                else if(k=="flipY")v.environment.mirrorY=value.toBool();
                else if(k=="hideCueOnOutput")v.environment.showMarkers=!value.toBool();
                else if(k=="showEnterInPreview")v.environment.enter=value.toBool();
            }
        }else if(unsupportedKeys.contains(k)){
            out.warnings.append(QStringLiteral("legacy preference not imported: ")+k);
        }else return portableFailure(QStringLiteral("unexpected legacy preset key: ")+k);
    }
    if(document.isEmpty()&&config.isEmpty())return portableFailure(QStringLiteral("empty legacy preset settings"));
    if(!txt::convertLegacyPresetSettings(document,v.settings,out.warnings)||!v.valid())
        return portableFailure(QStringLiteral("legacy settings cannot be represented safely"));
    return out;
}
}
txt::EncodeResult encodePortable(const Entry &entry){
    if(!validName(entry.name)||!entry.value.valid())return {{},QStringLiteral("invalid preset entry")};
    Value portable=entry.value;portable.localShortcuts={};
    const auto json=QJsonDocument(QJsonObject{{"format","studio-prompter-portable-preset"},{"version",1},
        {"name",entry.name},{"value",portable.json()}}).toJson(QJsonDocument::Indented);
    const auto bytes=QByteArray(PortableHeader)+"\n"+json;
    if(bytes.size()>MaxPortableBytes)return {{},QStringLiteral("portable preset exceeds size limit")};
    return {bytes,{}};
}
PortableRead decodePortable(const QByteArray &input){
    if(input.isEmpty()||input.size()>MaxPortableBytes)return portableFailure(QStringLiteral("invalid portable preset size"));
    QByteArray bytes=input;
    if(bytes.startsWith("\xEF\xBB\xBF"))bytes.remove(0,3);
    // Header is intentionally UTF-8/ASCII; support editor CRLF and BOM.
    const auto newline=bytes.indexOf('\n');
    QByteArray first=newline>=0?bytes.left(newline):bytes;
    if(first.endsWith('\r'))first.chop(1);
    const bool native=first==PortableHeader;
    QJsonObject root;QString why;
    if(!txt::readStrictJsonObject(native?bytes.mid(newline+1):bytes,root,why))return portableFailure(why);
    if(!native)return decodeLegacyPreset(root);
    if(root.size()!=4||root.value("format")!="studio-prompter-portable-preset"||!integer(root.value("version"),1,1)||
        !root.value("name").isString()||!validName(root.value("name").toString())||!root.value("value").isObject())
        return portableFailure(QStringLiteral("unsupported portable preset envelope"));
    PortableRead result;result.entry.name=root.value("name").toString();
    const auto value=root.value("value").toObject();
    if(value.contains("localShortcuts")||!Value::fromJson(value,result.entry.value))
        return portableFailure(QStringLiteral("invalid portable settings or device-local data"));
    return result;
}
Read readCatalog(const QString &path){
    Read r;const auto file=txt::readFile(path);r.stamp=file.stamp;r.diagnostic=file.diagnostic;
    if(file.stamp.state==txt::FileState::Present)decodeCatalog(file.bytes,r.catalog,r.diagnostic);
    return r;
}
txt::FileWrite writeCatalog(const Read &observed,const Catalog &candidate){
    if(!observed.ok()||observed.stamp.path.isEmpty())return refused(QStringLiteral("unreadable preset catalog; original preserved"));
    const auto encoded=encodeCatalog(candidate);if(!encoded.ok())return refused(encoded.diagnostic);
    const auto lockPath=observed.stamp.path+QStringLiteral(".lock");
    if(QFileInfo(lockPath).isSymLink())return refused(QStringLiteral("invalid catalog lock path"));
    QLockFile lock(lockPath);lock.setStaleLockTime(0);
    if(!lock.tryLock(0))return refused(QStringLiteral("preset catalog busy"),txt::WriteStatus::Conflict);
    const auto now=readCatalog(observed.stamp.path);
    if(!now.ok())return refused(QStringLiteral("current catalog unreadable; original preserved"));
    if(!txt::sameStamp(now.stamp,observed.stamp))return refused(QStringLiteral("preset catalog changed"),txt::WriteStatus::Conflict);
    return txt::writeFileAtomic(now.stamp,encoded.bytes);
}
}
