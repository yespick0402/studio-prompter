#include "script_file.hpp"
#include "script_document.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <iostream>
#include <stdexcept>
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static bool rawWrite(const QString &path,const QByteArray &b){
    QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::Truncate)&&f.write(b)==b.size()&&f.flush();
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        QTemporaryDir dir;check(dir.isValid(),"isolated temp directory");
        const QDateTime stamp(QDate(2026,12,16),QTime(13,59,8));
        check(suggestedScriptName(QStringLiteral("안녕하십니까\n두 번째 줄"),stamp)==QStringLiteral("20261216_135908_안녕하십니까.txt"),"dated first-line TXT suggestion");
        check(suggestedScriptName(QStringLiteral("  A/B:C?*  \nignored"),stamp)=="20261216_135908_A_B_C__.txt","unsafe filename separators replaced");
        check(suggestedScriptName(QStringLiteral("\nsecond"),stamp)==QStringLiteral("20261216_135908_대본.txt"),"empty first line fallback");
        const auto bounded=suggestedScriptName(QString(79,u'A')+QStringLiteral("😀Z"),stamp);
        check(bounded=="20261216_135908_"+QString(79,u'A')+".txt","filename cap never splits surrogate pair");
        auto path=dir.filePath(QStringLiteral("한글 대본.txt"));
        auto missing=readFile(path);check(missing.stamp.state==FileState::Missing&&missing.diagnostic.isEmpty(),"missing target snapshot");
        Script s;s.text=QStringLiteral("한글 ABC 😀\n\n끝\n");s.settings=defaultSettings();
        auto enc=encode(s,true);check(enc.ok(),"valid native TXT");
        auto first=writeFileAtomic(missing.stamp,enc.bytes);check(first.ok(),"atomic create");
        auto read=readFile(path);check(read.ok()&&read.bytes==enc.bytes&&sameStamp(read.stamp,first.stamp),"exact on-disk bytes and stamp");
        auto decoded=decode(read.bytes);check(decoded.kind==Kind::Native&&decoded.script.text==s.text,"native on-disk roundtrip");
        auto other=s;other.text+=QStringLiteral("수정");auto updated=encode(other,true);
        auto second=writeFileAtomic(read.stamp,updated.bytes);check(second.ok()&&readFile(path).bytes==updated.bytes,"atomic replace observed destination");
        check(writeFileAtomic(read.stamp,enc.bytes).status==WriteStatus::Conflict&&readFile(path).bytes==updated.bytes,"stale version rejected and current bytes preserved");
        check(writeFileAtomic(missing.stamp,enc.bytes).status==WriteStatus::Conflict&&readFile(path).bytes==updated.bytes,"existing name not silently overwritten");
        auto before=readFile(path);QFile f(path);check(f.open(QIODevice::ReadWrite),"external file opened");
        auto time=QFileInfo(path).lastModified();auto external=before.bytes;external[0]=external[0]=='X'?'Y':'X';
        check(f.write(external)==external.size()&&f.flush(),"external equal-length edit");
        check(f.setFileTime(time,QFileDevice::FileModificationTime),"restore external timestamp");f.close();
        check(writeFileAtomic(before.stamp,enc.bytes).status==WriteStatus::Conflict&&readFile(path).bytes==external,"hash detects same length and timestamp conflict");
        auto observed=readFile(path);check(QFile::remove(path),"external delete");
        check(writeFileAtomic(observed.stamp,enc.bytes).status==WriteStatus::Conflict&&!QFileInfo::exists(path),"deleted source not silently recreated");
        auto emptyPath=dir.filePath("empty.txt");auto empty=writeFileAtomic(readFile(emptyPath).stamp,{});
        check(empty.ok()&&readFile(emptyPath).ok()&&readFile(emptyPath).bytes.isEmpty(),"empty file distinct from missing");
        auto plainPath=dir.filePath("plain.txt");auto plain=encode(s,false);
        check(writeFileAtomic(readFile(plainPath).stamp,plain.bytes).ok()&&readFile(plainPath).bytes==s.text.toUtf8(),"pure UTF8 file export");
        check(readFile(dir.path()).stamp.state==FileState::Error,"directory rejected");
        check(readFile(dir.filePath("absent/child.txt")).stamp.state==FileState::Error,"missing parent rejected");
        check(!writeFileAtomic(FileStamp{},enc.bytes).ok(),"unobserved destination rejected");
        auto oversized=dir.filePath("oversized.txt");QFile huge(oversized);
        check(huge.open(QIODevice::WriteOnly)&&huge.resize(MaxFileBytes+1),"oversized sparse fixture");huge.close();
        check(readFile(oversized).stamp.state==FileState::Error,"oversized input rejected");
        check(!writeFileAtomic(readFile(plainPath).stamp,QByteArray(MaxFileBytes+1,'x')).ok()&&readFile(plainPath).bytes==plain.bytes,"oversized output leaves old bytes");
        auto replaceDir=dir.filePath("became-directory");auto missingDir=readFile(replaceDir);
        check(QDir().mkdir(replaceDir)&&!writeFileAtomic(missingDir.stamp,enc.bytes).ok()&&QFileInfo(replaceDir).isDir(),"destination changed to directory refused");
        auto vanished=dir.filePath("vanished");check(QDir().mkdir(vanished),"temporary parent fixture");
        auto noParent=readFile(QDir(vanished).filePath("file.txt"));check(QDir().rmdir(vanished)&&!writeFileAtomic(noParent.stamp,enc.bytes).ok(),"vanished parent failure");
#ifndef Q_OS_WIN
        auto link=dir.filePath("alias.txt");check(QFile::link(plainPath,link),"symlink fixture");
        check(readFile(link).stamp.state==FileState::Error,"symlink read refused");
        auto linkMissing=dir.filePath("late-link.txt");auto prior=readFile(linkMissing);
        check(QFile::link(plainPath,linkMissing)&&!writeFileAtomic(prior.stamp,enc.bytes).ok()&&readFile(plainPath).bytes==plain.bytes,"symlink race before write refused");
#endif
        // Path aliases through ordinary dot segments refer to the same target.
        check(sameStamp(readFile(plainPath).stamp,readFile(dir.path()+"/./plain.txt").stamp),"canonical parent path identity");
        check(rawWrite(path,enc.bytes),"recreate original fixture");
        check(readFile(path).ok()&&decode(readFile(path).bytes).kind==Kind::Native,"final original valid");
        std::cout<<"SCRIPT_FILE_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"SCRIPT_FILE_FAIL "<<e.what()<<"\n";return 1;}
}
