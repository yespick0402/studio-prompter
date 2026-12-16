#include "history_store.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QLockFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace prompter;
using namespace prompter::history;
static int checks=0;
static void check(bool b,const char *s){if(!b)throw std::runtime_error(s);++checks;std::cout<<"PASS "<<s<<"\n";}
static QByteArray bytes(const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))throw std::runtime_error("read fixture");return f.readAll();}
static void put(const QString &path,const QByteArray &data){QFile f(path);if(!f.open(QIODevice::WriteOnly|QIODevice::Truncate)||f.write(data)!=data.size())throw std::runtime_error("write fixture");}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        const auto t=QDateTime::fromString("2026-12-17T07:58:00.123+09:00",Qt::ISODateWithMs);
        Playback p;p.setRampSeconds(0);p.setEnd(90);p.setSpeed(10);
        Capture capture;
        check(!capture.begin(p,{},t)&&!capture.active(),"no round before start");
        p.toggle();
        check(capture.begin(p,QStringLiteral("C:\\private\\방송 😀.txt"),t)&&!capture.begin(p,{},t),"one initial capture");
        p.advance(.2);p.pause();p.advance(.2);
        check(!capture.finalize(p,Boundary::NaturalCompletion,t.addSecs(1))&&capture.active(),"pause does not finalize");
        p.setSpeed(0);p.advance(.2);
        check(!capture.finalize(p,Boundary::NaturalCompletion,t.addSecs(1))&&capture.active(),"zero speed does not finalize");
        p.setSpeed(10);p.toggle();for(int i=0;i<5;++i)p.advance(.2);
        check(p.reading().fullRun(),"existing engine full run");
        const auto record=capture.finalize(p,Boundary::NaturalCompletion,t.addSecs(2));
        check(record&&record->result()==Result::Completed&&record->name==QStringLiteral("방송 😀.txt")&&record->initialEstimate==1.0,"complete metadata basename initial estimate");
        check(record->movingSeconds==p.reading().movingSeconds&&record->elapsedSeconds==p.reading().elapsedSeconds&&std::abs(record->movingSeconds-1)<1e-8&&std::abs(record->elapsedSeconds-1.4)<1e-8,"existing timing preserved");
        check(record->startedAt==t&&record->endedAt==t.addSecs(2)&&!capture.finalize(p,Boundary::Reset,t.addSecs(3)),"UTC timestamp and one finalization");
        p.toggle();check(!capture.begin(p,{},t.addSecs(3)),"consumed capture cannot restart");
        Capture nextCapture;check(nextCapture.begin(p,{},t.addSecs(3)),"new replay capture");
        p.advance(.2);p.manualSeek(80);p.noteDocumentChange();p.advance(.2);
        const auto partial=nextCapture.finalize(p,Boundary::NaturalCompletion,t.addSecs(4));
        check(partial&&partial->result()==Result::Partial&&partial->manual&&partial->changed&&partial->name==QStringLiteral("제목 없음"),"partial flags and untitled");
        p.reset();p.manualSeek(40);p.protectedDecrease(10);p.protectedDecrease(2);
        Capture reverse;check(p.mode()==Playback::Mode::Reverse&&reverse.begin(p,"/private/reverse.txt",t.addSecs(5)),"reverse start");
        p.advance(.2);p.pause();p.advance(.2);
        const auto abandoned=reverse.finalize(p,Boundary::ConfirmedReplacement,t.addSecs(6));
        check(abandoned&&abandoned->result()==Result::Abandoned&&!abandoned->initialEstimate&&!abandoned->fromStart&&abandoned->startSpeed<0,"reverse abandoned unknown initial estimate");
        check(!reverse.finalize(p,Boundary::NormalQuit,t.addSecs(7))&&!reverse.begin(p,{},t.addSecs(7)),"consumed round not duplicated");
        p.reset();p.setSpeed(10);p.toggle();Capture reset;
        check(reset.begin(p,{},t.addSecs(8)),"reset starts new round");p.advance(.1);
        const auto resetRecord=reset.finalize(p,Boundary::Reset,t.addSecs(9));
        check(resetRecord&&resetRecord->result()==Result::Abandoned,"reset snapshots before reset");
        p.reset();p.toggle();Capture quit;check(quit.begin(p,{},t.addSecs(10)),"quit round");
        p.advance(.1);check(quit.finalize(p,Boundary::NormalQuit,t.addSecs(11)).has_value(),"normal quit boundary");
        p.reset();p.toggle();Capture zero;check(zero.begin(p,{},t)&&!zero.finalize(p,Boundary::Reset,t),"unmeasured round omitted");
        QTemporaryDir temp;check(temp.isValid(),"isolated directory");
        const auto dir=temp.filePath("history-v1");check(QDir().mkpath(dir),"dedicated directory");
        const auto path=QDir(dir).filePath("records.json"),source=temp.filePath(QStringLiteral("방송 😀.txt"));
        const QByteArray sentinel("PRIVATE BODY sentinel");put(source,sentinel);
        Store store(dir);QString why;
        check(store.read().ok()&&store.read().catalog.records.isEmpty(),"missing store empty");
        check(store.append(*record,why)&&why.isEmpty(),"atomic initial append");
        const auto initial=bytes(path);
        check(!initial.contains("PRIVATE BODY")&&!initial.contains("private")&&!initial.contains("scriptText"),"no body or full path");
        Store reopened(dir);auto loaded=reopened.read();
        check(loaded.ok()&&loaded.catalog.records.size()==1&&loaded.catalog.records.first().json()==record->json(),"exact persisted roundtrip");
        check(reopened.append(*record,why)&&bytes(path)==initial,"idempotent append no write");
        auto collision=*record;collision.movingSeconds=0;
        check(!reopened.append(collision,why)&&bytes(path)==initial,"conflicting ID refused");
        check(reopened.append(*partial,why)&&reopened.append(*abandoned,why)&&reopened.read().catalog.records.first().id==abandoned->id,"newest first");
        const auto validBytes=bytes(path);
        {QLockFile lock(path+".lock");check(lock.tryLock(0),"hold lock");
         check(!store.append(*resetRecord,why)&&!why.isEmpty()&&bytes(path)==validBytes,"busy writer preserves prior bytes");}
        check(!Store(temp.filePath("missing")).append(*record,why)&&!why.isEmpty(),"missing directory write failure");
        const auto blocked=temp.filePath("blocked");check(QDir().mkpath(blocked+"/records.json"),"nonregular fixture");
        check(!Store(blocked).append(*record,why)&&QFileInfo(blocked+"/records.json").isDir(),"directory destination refused");
        put(path,"{broken");
        check(!store.read().ok()&&!store.append(*record,why)&&bytes(path)=="{broken","corrupt bytes preserved");
        put(path,validBytes);Catalog parsed;check(decode(validBytes,parsed,why),"valid decode");
        auto bad=record->json();bad.insert("name","/secret/file.txt");Record scratch;
        check(!Record::fromJson(bad,scratch),"stored path refused");
        bad=record->json();bad.insert("status","abandoned");check(!Record::fromJson(bad,scratch),"inconsistent status refused");
        bad=record->json();bad.insert("elapsedSeconds",-1);check(!Record::fromJson(bad,scratch),"negative duration refused");
        bad=record->json();bad.insert("scriptText","private");check(!Record::fromJson(bad,scratch),"unknown body field refused");
        auto dup=validBytes;dup.replace("\"version\":1","\"version\":1,\"version\":1");
        check(!decode(dup,parsed,why)&&parsed.records.size()==3,"duplicate key refused without changing output");
        QJsonArray duplicateRows;duplicateRows.append(record->json());duplicateRows.append(record->json());
        check(!decode(QJsonDocument(QJsonObject{{"format","studio-prompter-history"},{"version",1},{"records",duplicateRows}}).toJson(),parsed,why),"duplicate IDs refused");
        check(!decode(QByteArray(MaxHistoryBytes+1,'x'),parsed,why),"oversized history refused");
        Catalog many;
        for(int i=0;i<MaxRecords;++i){
            auto v=*record;v.id=QUuid::createUuid().toString(QUuid::WithoutBraces);v.startedAt=t.addSecs(i);v.endedAt=v.startedAt.addSecs(2);
            if(!many.insert(v))throw std::runtime_error("retention fixture");
        }
        check(many.valid()&&many.records.size()==500&&many.records.last().startedAt==t,"500 initial records");
        const auto encoded=encode(many);check(encoded.ok(),"500 record encoding");put(path,encoded.bytes);
        auto next=*record;next.id=QUuid::createUuid().toString(QUuid::WithoutBraces);next.startedAt=t.addSecs(500);next.endedAt=next.startedAt.addSecs(2);
        check(store.append(next,why),"append 501st on disk");loaded=Store(dir).read();
        check(loaded.ok()&&loaded.catalog.records.size()==500&&loaded.catalog.records.first().id==next.id&&loaded.catalog.records.last().startedAt==t.addSecs(1),"oldest pruned across reopen");
        check(bytes(source)==sentinel,"source TXT unchanged");
        check(fileNameOnly(QStringLiteral("/one/two/"))==QStringLiteral("제목 없음")&&fileNameOnly("C:local.txt")=="local.txt","basename sanitation");
        const auto beforeDelete=loaded.catalog;
        const QSet<QString> selected{beforeDelete.records.at(0).id,beforeDelete.records.at(1).id};
        check(store.erase(beforeDelete,selected,why)&&store.read().catalog.records.size()==498,"multiple delete persisted");
        check(!store.erase(beforeDelete,selected,why),"stale delete refused");
        auto afterDelete=store.read().catalog;
        check(!store.erase(afterDelete,QSet<QString>{"not an id"},why),"unknown delete refused");
        check(store.erase(afterDelete,QSet<QString>{afterDelete.records.first().id},why),"single delete");
        afterDelete=store.read().catalog;QSet<QString> all;
        for(const auto &row:afterDelete.records)all.insert(row.id);
        check(store.erase(afterDelete,all,why)&&Store(dir).read().catalog.records.isEmpty()&&bytes(source)==sentinel,"all delete persisted source preserved");
        std::cout<<"HISTORY_STORE_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"HISTORY_STORE_FAIL "<<e.what()<<"\n";return 1;}
}
