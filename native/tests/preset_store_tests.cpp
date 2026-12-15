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
        check(Value::fromJson(v.json(),parsed)&&parsed.localShortcuts.isEmpty()&&parsed.json()==v.json(),"legacy value without shortcut table unchanged");
        auto malformed=withKeys;malformed.localShortcuts.insert("platform","unknown");
        check(!malformed.valid(),"unknown shortcut platform refused");
        malformed=withKeys;malformed.localShortcuts.insert("operator",QJsonArray{});
        check(!malformed.valid(),"incomplete shortcut table refused");
        auto raw=v.json();raw.insert("localShortcuts",QJsonObject{});
        check(!Value::fromJson(raw,parsed),"explicit empty shortcut object refused");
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
