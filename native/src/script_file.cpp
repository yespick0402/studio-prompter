#include "script_file.hpp"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <utility>
#include <QSaveFile>
#include <QCryptographicHash>

namespace prompter::txt {
namespace {
FileRead readError(const QString &path,const QString &why){
    FileRead r;r.stamp.path=path;r.diagnostic=why;return r;
}
FileWrite writeError(WriteStatus status,const QString &why){
    FileWrite r;r.status=status;r.diagnostic=why;return r;
}
QString cleanTarget(const QString &input){
    if(input.trimmed().isEmpty()||input.contains(QChar(u'\0')))return {};
    QFileInfo f(input);
    // Resolve the existing parent, not the target (never follow a final link).
    QFileInfo parent(f.absolutePath());
    if(!parent.exists()||!parent.isDir())return {};
    const auto directory=parent.canonicalFilePath();
    if(directory.isEmpty()||f.fileName().isEmpty()||f.fileName()=="."||f.fileName()=="..")return {};
    return QDir(directory).filePath(f.fileName());
}
QByteArray hash(const QByteArray &b){return QCryptographicHash::hash(b,QCryptographicHash::Sha256);}
}
QString suggestedScriptName(const QString &body,const QDateTime &localTime){
    QString title=body.section(u'\n',0,0).trimmed();
    const QString forbidden=QStringLiteral("<>:\"/\\|?*");
    for(qsizetype i=0;i<title.size();++i)
        if(title.at(i).unicode()<32||title.at(i).unicode()==127||forbidden.contains(title.at(i)))title[i]=u'_';
    if(title.size()>80){
        int count=80;if(title.at(count-1).isHighSurrogate()&&title.at(count).isLowSurrogate())--count;
        title.truncate(count);
    }
    while(!title.isEmpty()&&(title.endsWith(u'.')||title.endsWith(u' ')))title.chop(1);
    if(title.isEmpty())title=QStringLiteral("대본");
    const auto time=localTime.isValid()?localTime:QDateTime::currentDateTime();
    return time.toString(QStringLiteral("yyyyMMdd_HHmmss_"))+title+QStringLiteral(".txt");
}
FileRead readFile(const QString &input){
    const auto path=cleanTarget(input);
    if(path.isEmpty())return readError(input,QStringLiteral("invalid path or missing parent directory"));
    QFileInfo info(path);
    if(info.isSymLink())return readError(path,QStringLiteral("symbolic link destination refused"));
    if(!info.exists()){
        // QFileInfo can report false for inaccessible paths. A readable
        // parent is required before treating a name as absent.
        if(!QFileInfo(info.absolutePath()).isReadable())return readError(path,QStringLiteral("parent directory not readable"));
        FileRead r;r.stamp={FileState::Missing,path,{},0};return r;
    }
    if(!info.isFile()||info.size()<0||info.size()>MaxFileBytes)return readError(path,QStringLiteral("not a regular file or file size exceeds limit"));
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly))return readError(path,f.errorString());
    auto data=f.read(MaxFileBytes+1);
    if(f.error()!=QFileDevice::NoError||data.size()>MaxFileBytes||!f.atEnd()||data.size()!=f.size())
        return readError(path,QStringLiteral("file read failed, changed or exceeds limit"));
    QFileInfo after(path);
    if(after.isSymLink()||!after.isFile()||after.size()!=data.size()||after.lastModified()!=info.lastModified())
        return readError(path,QStringLiteral("file changed while reading"));
    FileRead r;r.stamp={FileState::Present,path,hash(data),data.size()};r.bytes=std::move(data);return r;
}
bool sameStamp(const FileStamp &a,const FileStamp &b){
    if(a.state==FileState::Error||b.state==FileState::Error||a.state!=b.state||a.path!=b.path)return false;
    return a.state==FileState::Missing||(a.size==b.size&&a.sha256==b.sha256);
}
FileWrite writeFileAtomic(const FileStamp &expected,const QByteArray &bytes){
    if(expected.state==FileState::Error||expected.path.isEmpty()||bytes.size()>MaxFileBytes)
        return writeError(WriteStatus::Error,QStringLiteral("invalid expected file state or data exceeds limit"));
    const auto current=readFile(expected.path);
    if(current.stamp.state==FileState::Error)return writeError(WriteStatus::Error,current.diagnostic);
    if(!sameStamp(expected,current.stamp))return writeError(WriteStatus::Conflict,QStringLiteral("destination changed since it was observed"));
    QSaveFile f(expected.path);
    f.setDirectWriteFallback(false);
    if(!f.open(QIODevice::WriteOnly))return writeError(WriteStatus::Error,f.errorString());
    if(f.write(bytes)!=bytes.size()){
        const auto why=f.errorString();f.cancelWriting();return writeError(WriteStatus::Error,why);
    }
    // Recheck after writing temporary data, before replacing the target.
    const auto beforeCommit=readFile(expected.path);
    if(!sameStamp(expected,beforeCommit.stamp)){
        f.cancelWriting();
        return writeError(beforeCommit.stamp.state==FileState::Error?WriteStatus::Error:WriteStatus::Conflict,
                          beforeCommit.diagnostic.isEmpty()?QStringLiteral("destination changed before commit"):beforeCommit.diagnostic);
    }
    if(!f.commit())return writeError(WriteStatus::Error,f.errorString());
    FileWrite r;r.status=WriteStatus::Written;r.stamp={FileState::Present,expected.path,hash(bytes),bytes.size()};return r;
}
}
