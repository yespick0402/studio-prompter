#include "script_recovery.hpp"
#include "output_geometry.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <iostream>
#include <stdexcept>
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *name){if(!ok)throw std::runtime_error(name);++checks;std::cout<<"PASS "<<name<<"\n";}
static bool rawWrite(const QString &path,const QByteArray &data){
    QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::Truncate)&&f.write(data)==data.size()&&f.flush();
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        QTemporaryDir temp;check(temp.isValid(),"private recovery test directory");
        const auto root=temp.filePath("recovery");const auto slot=QDir(root).filePath("draft.recovery");
        const auto source=temp.filePath(QStringLiteral("원본.txt"));
        check(rawWrite(source,"original bytes"),"source sentinel created");
        Script script;script.settings=defaultSettings();script.text=QStringLiteral("미저장 한글 ABC 😀\n\n끝");
        script.characterRuns={{0,3,QJsonObject{{"foreground","#FFFF3333"}}}};
        const auto encoded=encode(script,true);check(encoded.ok(),"native recovery fixture");
        RecoveryDraft draft{encoded.bytes,source};
        QString why;
        {
            RecoveryStore store(root);
            check(!store.ownsLock()&&store.read().state==RecoveryState::Error&&!store.checkpoint(draft,why)&&!store.discard(why),"no recovery operations without lock");
            check(store.acquire(why)&&store.ownsLock()&&why.isEmpty(),"exclusive recovery lock acquired");
            check(store.read().state==RecoveryState::Missing,"initial slot absent");
            RecoveryStore contender(root);
            check(!contender.acquire(why)&&!contender.ownsLock(),"second instance denied");
            check(!contender.checkpoint(draft,why)&&!contender.discard(why),"contender cannot write or discard");
            check(store.checkpoint(draft,why)&&why.isEmpty(),"atomic checkpoint");
            auto r=store.read();check(r.state==RecoveryState::Ready&&r.draft.nativeBytes==encoded.bytes&&r.draft.sourceHint==source,"exact draft and source hint recovered");
            check(decode(r.draft.nativeBytes).script.text==script.text&&readFile(source).bytes=="original bytes","native draft valid and source untouched");
            const auto stable=readFile(slot);
            check(store.checkpoint(draft,why)&&sameStamp(stable.stamp,readFile(slot).stamp),"identical checkpoint stable");
            check(!store.checkpoint({QByteArray("plain"),source},why)&&readFile(slot).bytes==stable.bytes,"invalid payload leaves previous checkpoint intact");
            check(!store.checkpoint({encoded.bytes,QString(4097,u'x')},why)&&readFile(slot).bytes==stable.bytes,"oversized hint rejected without replacement");
            check(!store.checkpoint({encoded.bytes,QStringLiteral("bad\nhint")},why)&&readFile(slot).bytes==stable.bytes,"control character hint rejected");
            auto next=script;next.text+=QStringLiteral(" 추가");auto nextBytes=encode(next,true);
            check(nextBytes.ok()&&store.checkpoint({nextBytes.bytes,source},why)&&store.read().draft.nativeBytes==nextBytes.bytes,"new checkpoint replaces old atomically");
        }
        // Destructor simulates the boundary of a later app session; it
        // releases the lock but deliberately does not discard unsaved data.
        RecoveryStore reopened(root);check(reopened.acquire(why)&&reopened.read().state==RecoveryState::Ready,"reopened session retains prior draft");
        check(reopened.read().draft.nativeBytes!=encoded.bytes&&readFile(source).bytes=="original bytes","latest draft retained separately");
        auto damaged=readFile(slot).bytes;damaged[damaged.size()-1]=damaged.endsWith('X')?'Y':'X';
        check(rawWrite(slot,damaged)&&reopened.read().state==RecoveryState::Error,"corrupt checksum refused");
        check(!reopened.checkpoint(draft,why)&&readFile(slot).bytes==damaged,"corrupt draft never automatically overwritten");
        check(reopened.discard(why)&&reopened.read().state==RecoveryState::Missing&&readFile(source).bytes=="original bytes","explicit discard removes only recovery slot");
        check(reopened.discard(why),"discard absent slot idempotent");
        check(reopened.checkpoint(draft,why),"new checkpoint after explicit discard");
        auto valid=readFile(slot).bytes;const auto nl=valid.indexOf('\n');check(nl>0,"header delimiter exists");
        auto invalid=valid;invalid.insert(1,"\"magic\":\"StudioPrompter-Recovery-1\",");
        check(rawWrite(slot,invalid)&&reopened.read().state==RecoveryState::Error,"duplicate header key refused");
        check(reopened.discard(why)&&QDir().mkdir(slot)&&!reopened.discard(why)&&!reopened.checkpoint(draft,why),"directory at slot not deleted or overwritten");
        check(QDir().rmdir(slot),"directory fixture removed");
#ifndef Q_OS_WIN
        check(QFile::link(source,slot),"recovery symlink fixture");
        check(reopened.read().state==RecoveryState::Error&&!reopened.discard(why)&&!reopened.checkpoint(draft,why)&&readFile(source).bytes=="original bytes","symlink slot refused without source mutation");
        check(QFile::remove(slot),"symlink fixture removed");
        const auto link=temp.filePath("root-link");check(QFile::link(root,link),"recovery root symlink fixture");
        RecoveryStore linked(link);check(!linked.acquire(why),"symlink root refused");
#endif
        RecoveryStore relative("relative-recovery");check(!relative.acquire(why),"relative recovery directory refused");
        check(readFile(source).bytes=="original bytes","all operations preserve source");
        // Opt-in geometry recovery keeps the identical envelope, lock and
        // atomic write rules, while accepting both native metadata versions.
        const auto geometryRoot=temp.filePath("geometry-recovery");
        const auto geometrySlot=QDir(geometryRoot).filePath("draft.recovery");
        const auto schema=OutputSchema::Geometry;
        auto v2=script;v2.settings=defaultSettings(schema);
        prompter::output::Geometry g;g.canvasHeight=1707;g.marginLeft=1234;g.marginRight=2468;
        g.leadVisible=false;g.leadPosition=2345;g.leadColor="#FF123456";g.leadOpacity=70;
        g.startMode="custom";g.startPosition=11111;g.endMode="top";
        v2.settings->insert("output",g.json());
        const auto v2Bytes=encode(v2,true,schema);
        check(v2Bytes.ok()&&decode(v2Bytes.bytes).kind==Kind::Error,"valid geometry recovery fixture is not accepted by classic codec");
        {
            RecoveryStore classic(geometryRoot);
            check(classic.acquire(why)&&classic.checkpoint(draft,why),"classic session creates existing v1 checkpoint");
            const auto stable=readFile(geometrySlot);
            check(!classic.checkpoint({v2Bytes.bytes,source},why)&&readFile(geometrySlot).bytes==stable.bytes,"classic writer rejects v2 without replacing v1");
        }
        {
            RecoveryStore geometry(geometryRoot,schema);
            check(geometry.acquire(why),"geometry session acquires same recovery slot");
            const auto previous=geometry.read();
            const auto migrated=decode(previous.draft.nativeBytes,false,TextEncoding::Unicode,schema);
            check(previous.state==RecoveryState::Ready&&previous.draft.nativeBytes==encoded.bytes&&migrated.kind==Kind::Native&&migrated.script.settings->value("output").toObject()==prompter::output::Geometry{}.json(),"geometry reader accepts v1 exact bytes with historical defaults");
            check(geometry.checkpoint({v2Bytes.bytes,source},why),"atomic v1 to v2 recovery checkpoint");
            const auto newer=geometry.read();const auto stable=readFile(geometrySlot);
            auto restored=decode(newer.draft.nativeBytes,false,TextEncoding::Unicode,schema);
            check(newer.state==RecoveryState::Ready&&newer.draft.nativeBytes==v2Bytes.bytes&&newer.draft.sourceHint==source&&restored.kind==Kind::Native&&restored.script.text==script.text&&restored.script.settings->value("output").toObject()==g.json()&&restored.script.characterRuns.size()==1&&restored.script.characterRuns[0].style==script.characterRuns[0].style,"exact v2 geometry style text and source hint recover");
            check(geometry.checkpoint({v2Bytes.bytes,source},why)&&sameStamp(stable.stamp,readFile(geometrySlot).stamp),"identical geometry checkpoint stable");
            auto tampered=v2Bytes.bytes;tampered[0]='X';
            check(decode(tampered,false,TextEncoding::Unicode,schema).kind!=Kind::Native&&!geometry.checkpoint({tampered,source},why)&&readFile(geometrySlot).bytes==stable.bytes,"edited-body geometry payload refused without checkpoint loss");
            // Mutate parsed metadata, independent of writer indentation.
            const auto begin=v2Bytes.bytes.lastIndexOf(header().toUtf8());
            const auto end=v2Bytes.bytes.lastIndexOf(footer().toUtf8());
            check(begin>=0&&end>begin,"geometry metadata boundaries found");
            const auto jsonStart=begin+header().toUtf8().size();
            QJsonParseError parseError;
            const auto metadata=QJsonDocument::fromJson(v2Bytes.bytes.mid(jsonStart,end-jsonStart),&parseError);
            check(parseError.error==QJsonParseError::NoError&&metadata.isObject(),"geometry fixture metadata parses");
            auto rootMeta=metadata.object();auto settings=rootMeta.value("settings").toObject();auto output=settings.value("output").toObject();
            check(output.value("canvasHeight").toInt()==1707,"geometry fixture contains expected original height");
            output.insert("canvasHeight",1);settings.insert("output",output);rootMeta.insert("settings",settings);
            const auto malformed=v2Bytes.bytes.left(jsonStart)+QJsonDocument(rootMeta).toJson(QJsonDocument::Compact)+v2Bytes.bytes.mid(end);
            check(malformed!=v2Bytes.bytes&&rootMeta.value("settings").toObject().value("output").toObject().value("canvasHeight").toInt()==1,"invalid geometry fixture actually mutated");
            check(decode(malformed,false,TextEncoding::Unicode,schema).kind==Kind::Error,"invalid geometry codec rejects malformed payload");
            check(!geometry.checkpoint({malformed,source},why)&&!why.isEmpty()&&readFile(geometrySlot).bytes==stable.bytes,"invalid geometry metadata refused without checkpoint loss");
            RecoveryStore contender(geometryRoot);
            check(!contender.acquire(why),"classic and geometry share one writer lock");
        }
        {
            RecoveryStore classic(geometryRoot);
            check(classic.acquire(why)&&classic.read().state==RecoveryState::Error,"classic reader refuses v2 instead of dropping geometry");
            const auto before=readFile(geometrySlot);
            check(!classic.checkpoint(draft,why)&&readFile(geometrySlot).bytes==before.bytes,"classic writer cannot silently replace newer recovery");
        }
        {
            RecoveryStore geometry(geometryRoot,schema);
            check(geometry.acquire(why)&&geometry.read().draft.nativeBytes==v2Bytes.bytes,"geometry survives later session and refused classic write");
            check(geometry.discard(why)&&geometry.read().state==RecoveryState::Missing&&readFile(source).bytes=="original bytes","geometry discard never modifies original source");
        }
        std::cout<<"SCRIPT_RECOVERY_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"SCRIPT_RECOVERY_FAIL "<<e.what()<<"\n";return 1;}
}
