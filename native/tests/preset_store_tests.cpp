#include "preset_store.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QLockFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <iostream>
#include <stdexcept>

using namespace prompter;
using namespace prompter::preset;
static int checks=0;
static void check(bool b,const char *s){if(!b)throw std::runtime_error(s);++checks;std::cout<<"PASS "<<s<<"\n";}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        Value v;check(v.valid(),"factory value valid");
        v.environment.speed=23;v.environment.zoom=150;v.environment.mirrorX=true;
        auto style=v.settings.value("defaultStyle").toObject();style.insert("foreground","#FF00FF00");v.settings.insert("defaultStyle",style);
        check(v.valid(),"changed document defaults and environment valid");
        auto invalid=v;invalid.environment.speed=-1;check(!invalid.valid(),"negative preset speed rejected");
        invalid=v;invalid.settings.insert("scriptText","private");check(!invalid.valid(),"unknown setting and script data rejected");
        // Local tables are optional and do not change old catalog bytes.
        auto withKeys=v;QJsonArray operators,edits;
        for(int i=0;i<13;++i)operators.append(QString::number(i+1));
        for(int i=0;i<11;++i)edits.append(QStringLiteral("F%1").arg(i+1));
        withKeys.localShortcuts={{"platform","windows"},{"operator",operators},{"edit",edits}};
        Value parsed;
        check(withKeys.valid()&&Value::fromJson(withKeys.json(),parsed)&&parsed.json()==withKeys.json(),"local shortcut structural roundtrip");
        auto withPin=withKeys;auto extended=operators;extended.insert(7,QStringLiteral("F6"));withPin.localShortcuts.insert("operator",extended);
        check(withPin.valid()&&Value::fromJson(withPin.json(),parsed)&&parsed.json()==withPin.json(),"extended operator shortcut table structural roundtrip");
        auto newer=withPin;extended.append("Shift+Left");extended.append("unassigned");extended.append("2");extended.append("5");
        auto extendedEdit=edits;extendedEdit.append("Ctrl+B");extendedEdit.append("Ctrl+I");extendedEdit.append("Ctrl+U");extendedEdit.append("unassigned");
        newer.localShortcuts.insert("operator",extended);newer.localShortcuts.insert("edit",extendedEdit);
        check(newer.valid()&&Value::fromJson(newer.json(),parsed)&&parsed.json()==newer.json(),"two speed steps and formatting shortcut structural roundtrip");
        const auto newPortable=encodePortable(Entry{QStringLiteral("new local"),newer});
        check(newPortable.ok()&&!newPortable.bytes.contains("localShortcuts")&&decodePortable(newPortable.bytes).ok(),"portable export still excludes expanded local keys");
        check(Value::fromJson(v.json(),parsed)&&parsed.localShortcuts.isEmpty()&&parsed.json()==v.json(),"legacy value without shortcut table unchanged");
        auto malformed=withKeys;malformed.localShortcuts.insert("platform","unknown");
        check(!malformed.valid(),"unknown shortcut platform refused");
        malformed=withKeys;malformed.localShortcuts.insert("operator",QJsonArray{});
        check(!malformed.valid(),"incomplete shortcut table refused");
        auto raw=v.json();raw.insert("localShortcuts",QJsonObject{});
        check(!Value::fromJson(raw,parsed),"explicit empty shortcut object refused");
        // Native TXT is editable JSON, but strict on decoded duplicate keys,
        // unknown fields, schema, local shortcuts, and version.
        const Entry portableEntry{QStringLiteral("방송용 😀"),withKeys};
        const auto portable=encodePortable(portableEntry);
        check(portable.ok()&&portable.bytes.startsWith("STUDIO PROMPTER PRO 2.0 PRESET\n")&&
            !portable.bytes.contains("localShortcuts"),"portable TXT excludes local shortcut data");
        const auto imported=decodePortable(portable.bytes);
        check(imported.ok()&&!imported.legacy&&imported.entry.name==portableEntry.name&&imported.entry.value.json()==v.json(),"portable TXT roundtrip exact portable value");
        auto windows=portable.bytes;windows.replace("\n","\r\n");windows.prepend("\xEF\xBB\xBF");
        check(decodePortable(windows).ok(),"portable UTF8 BOM and CRLF");
        auto edited=portable.bytes;edited.replace("\"speed\": 23","\"speed\": 42");
        check(decodePortable(edited).ok()&&decodePortable(edited).entry.value.environment.speed==42,"human edited portable setting");
        auto dup=portable.bytes;dup.replace("\"version\": 1","\"version\": 1, \"version\": 1");
        check(!decodePortable(dup).ok(),"portable duplicate JSON key rejected");
        auto wrongVersion=portable.bytes;wrongVersion.replace("\"version\": 1","\"version\": 2");
        check(!decodePortable(wrongVersion).ok(),"unknown portable version rejected");
        auto extra=portable.bytes;extra.replace("\"speed\": 23","\"speed\": 23, \"scriptText\": \"secret\"");
        check(!decodePortable(extra).ok(),"portable unknown script field rejected");
        auto invalidSpeed=portable.bytes;invalidSpeed.replace("\"speed\": 23","\"speed\": -5");
        check(!decodePortable(invalidSpeed).ok()&&!decodePortable(QByteArray(MaxPortableBytes+1,'x')).ok(),"portable bounds and negative speed refused");
        const auto localEnvelope=QByteArray("STUDIO PROMPTER PRO 2.0 PRESET\n")+QJsonDocument(QJsonObject{
            {"format","studio-prompter-portable-preset"},{"version",1},{"name","local"},{"value",withKeys.json()}}).toJson();
        check(!decodePortable(localEnvelope).ok(),"portable import refuses injected local keys");
        // Source-derived fixture: actual v1.2.7 serializer envelope and
        // defaultConfig values (main 65b6b95e92f4c5094dcdb32f22959ffa83f81365).
        QJsonObject legacyConfig{{"fontFamily","'Pretendard', 'Malgun Gothic', sans-serif"},{"fontWeight","700"},
            {"fontSize",90},{"letterSpacing",4},{"lineHeight",1.5},{"paraGap",.3},{"textColor","#ffffff"},{"bgColor","#000000"},{"textAlign","center"},
            {"padLeft",150},{"padRight",150},{"padTop",0},{"padBottom",200},{"startOffsetPct",65},{"endMode","leadLine"},
            {"canvasWidth",1920},{"canvasHeight",1080},{"leadEnabled",true},{"leadPos",50},{"leadThickness",4},{"leadColor","#ff2222"},{"leadOpacity",85},
            {"flipX",true},{"flipY",false},{"hideCueOnOutput",false},{"showEnterInPreview",true},{"targetSpeed",24},
            {"startBroadcastFullscreen",true},{"syncEditorCaretToPreview",true},{"speedStep",2},{"dampingSec",.3},{"jumpLines",1},
            {"allowMouseControlWhilePlaying",false},{"pastePlainText",true},{"hotkeys",QJsonObject{{"playPause","Space"}}}};
        const auto legacyBytes=[&](const QJsonObject &settings){return QJsonDocument(QJsonObject{
            {"format","studio-prompter-preset"},{"version",1},{"name",QStringLiteral("기존 방송용")},{"settings",settings}}).toJson(QJsonDocument::Indented);};
        auto legacy=decodePortable(legacyBytes(legacyConfig));
        check(legacy.ok()&&legacy.legacy&&legacy.entry.value.localShortcuts.isEmpty()&&!legacy.warnings.isEmpty(),"legacy real export envelope converts with warnings and no keys");
        const auto oldStyle=legacy.entry.value.settings.value("defaultStyle").toObject();
        const auto oldOutput=legacy.entry.value.settings.value("output").toObject();
        check(oldStyle.value("fontSize").toInt()==45&&oldStyle.value("spacing").toDouble()==2&&oldStyle.value("weight").toInt()==700&&
            oldOutput.value("canvasHeight").toInt()==540&&oldOutput.value("marginLeft").toInt()==781&&oldOutput.value("startPosition").toInt()==6500&&
            oldOutput.value("leadThicknessHalfPx").toInt()==4,"legacy width scaling and output geometry");
        check(legacy.entry.value.environment.speed==24&&legacy.entry.value.environment.mirrorX&&legacy.entry.value.environment.enter&&
            legacy.entry.value.environment.showMarkers,"legacy supported environment mapping");
        legacyConfig.insert("targetSpeed",-24);
        auto reverse=decodePortable(legacyBytes(legacyConfig));
        check(reverse.ok()&&reverse.entry.value.environment.speed==0,"legacy negative speed never starts reverse");
        legacyConfig.insert("selectedScreenIdx",1);
        check(!decodePortable(legacyBytes(legacyConfig)).ok(),"legacy excluded device identity rejected");
        legacyConfig.remove("selectedScreenIdx");legacyConfig.insert("flipX","true");
        check(!decodePortable(legacyBytes(legacyConfig)).ok(),"legacy malformed mapped field refused");
        check(!decodePortable("{\"format\":\"studio-prompter-preset\",\"format\":\"studio-prompter-preset\",\"version\":1,\"name\":\"x\",\"settings\":{}}").ok(),"legacy duplicate keys refused");
        std::cout<<"PRESET_PORTABLE_PASS native=1 editable=1 legacy=1 duplicate_guard=1 local_excluded=1 reverse_guard=1\n";
        Catalog c;
        check(c.add(QStringLiteral("  방송용  "),v)&&c.entries[0].name==QStringLiteral("방송용"),"normalized Korean preset name");
        check(c.add("Studio",Value{})&&!c.add("studio",v)&&!c.add(" \n ",v),"casefold collision and empty name rejected");
        check(c.add(QStringLiteral("Caf\u00e9"),v)&&!c.add(QStringLiteral("Cafe\u0301"),v),"Unicode canonical name collision");
        check(!c.add(QStringLiteral("line\nbreak"),v)&&!c.add(QString(81,u'x'),v),"unsafe or long names rejected");
        check(c.setDefault("studio")&&c.defaultName=="Studio","default canonical reference");
        check(c.rename("Studio","Studio 2")&&c.defaultName=="Studio 2","rename keeps default reference");
        check(!c.rename("Studio 2",QStringLiteral("방송용"))&&c.defaultName=="Studio 2","rename collision preserves state");
        check(c.duplicate(QStringLiteral("방송용"),"Copy")&&c.entries[c.indexOf("copy")].value.json()==v.json(),"duplicate exact independent value");
        auto changed=v;changed.environment.zoom=200;
        check(c.replace("Copy",changed)&&c.entries[c.indexOf("copy")].value.environment.zoom==200&&c.entries[0].value.environment.zoom==150,"overwrite only selected preset");
        check(!c.replace("Copy",invalid)&&!c.setDefault("missing"),"invalid mutation rejected");
        check(c.remove("Studio 2")&&c.defaultName.isEmpty()&&c.entries.size()==3,"remove default falls back to factory without deleting other presets");
        check(c.setDefault("Copy")&&c.valid(),"catalog valid");
        const auto encoded=encodeCatalog(c);check(encoded.ok(),"canonical catalog encode");
        Catalog round;QString why;
        check(decodeCatalog(encoded.bytes,round,why)&&encodeCatalog(round).bytes==encoded.bytes,"exact catalog roundtrip");
        auto bad=encoded.bytes;bad.replace("\"version\":1","\"version\":1,\"version\":1");
        check(!decodeCatalog(bad,round,why)&&encodeCatalog(round).bytes==encoded.bytes,"duplicate key rejected without mutation");
        auto obj=QJsonDocument::fromJson(encoded.bytes).object();obj.insert("default","missing");
        check(!decodeCatalog(QJsonDocument(obj).toJson(QJsonDocument::Compact),round,why),"dangling default rejected");
        obj=QJsonDocument::fromJson(encoded.bytes).object();auto entries=obj.value("entries").toArray();entries.append(entries[0]);obj.insert("entries",entries);
        check(!decodeCatalog(QJsonDocument(obj).toJson(QJsonDocument::Compact),round,why),"duplicate entry rejected");
        check(!decodeCatalog(QByteArray(MaxCatalogBytes+1,'x'),round,why),"catalog size bound");
        Catalog limit;for(int i=0;i<MaxPresets;++i)if(!limit.add(QString::number(i),Value{}))throw std::runtime_error("limit fixture");
        check(!limit.add("extra",v)&&limit.valid(),"catalog count bound");
        QTemporaryDir dir;check(dir.isValid(),"isolated catalog directory");
        const auto path=dir.filePath("presets.json");
        const auto empty=readCatalog(path);check(empty.ok()&&empty.stamp.state==txt::FileState::Missing&&empty.catalog.entries.isEmpty(),"missing catalog initializes empty");
        check(writeCatalog(empty,c).ok(),"atomic catalog create");
        const auto first=readCatalog(path);check(first.ok()&&encodeCatalog(first.catalog).bytes==encoded.bytes,"catalog persisted exactly");
        auto next=first.catalog;check(next.rename("Copy","New copy")&&writeCatalog(first,next).ok(),"atomic catalog update");
        const auto second=readCatalog(path);
        check(writeCatalog(first,c).status==txt::WriteStatus::Conflict&&encodeCatalog(readCatalog(path).catalog).bytes==encodeCatalog(next).bytes,"stale catalog cannot overwrite newer preferences");
        {QLockFile lock(path+".lock");check(lock.tryLock(0),"cooperating lock acquired");
         check(writeCatalog(second,c).status==txt::WriteStatus::Conflict,"concurrent writer refused");}
        QFile file(path);check(file.open(QIODevice::WriteOnly|QIODevice::Truncate)&&file.write("broken")==6,"corrupt catalog fixture");file.close();
        const auto corrupt=readCatalog(path);check(!corrupt.ok()&&corrupt.stamp.state==txt::FileState::Present,"corrupt catalog distinct from absent");
        check(!writeCatalog(corrupt,c).ok()&&!writeCatalog(second,c).ok()&&txt::readFile(path).bytes=="broken","corruption never overwritten");
        std::cout<<"PRESET_STORE_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"PRESET_STORE_FAIL "<<e.what()<<"\n";return 1;}
}
