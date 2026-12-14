#include "script_recovery.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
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
        std::cout<<"SCRIPT_RECOVERY_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"SCRIPT_RECOVERY_FAIL "<<e.what()<<"\n";return 1;}
}
