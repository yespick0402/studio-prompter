#include "script_recovery.hpp"
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QLockFile>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <utility>
#include <cmath>

namespace prompter::txt {
namespace {
constexpr auto Magic="StudioPrompter-Recovery-1";
constexpr qsizetype MaxHeader=64*1024;
QByteArray digest(const QByteArray &data){return QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();}
RecoveryRead failure(const QString &why){RecoveryRead r;r.diagnostic=why;return r;}
bool validHint(const QString &s){
    if(s.size()>4096)return false;
    for(auto c:s)if(c.unicode()<32||c.unicode()==127)return false;
    return true;
}
QByteArray envelope(const RecoveryDraft &draft,QString &why,OutputSchema schema){
    if(!validHint(draft.sourceHint)){why=QStringLiteral("invalid recovery source hint");return {};}
    if(draft.nativeBytes.isEmpty()||draft.nativeBytes.size()>MaxFileBytes){why=QStringLiteral("invalid recovery payload size");return {};}
    const auto decoded=decode(draft.nativeBytes,false,TextEncoding::Unicode,schema);
    if(decoded.kind!=Kind::Native){why=QStringLiteral("recovery requires valid native TXT");return {};}
    // Bind the display hint as well as the exact native payload into the
    // checksum. Do not use the hint as a filesystem destination.
    const QByteArray hint=draft.sourceHint.toUtf8();
    const QJsonObject header{{"magic",QString::fromLatin1(Magic)},{"sourceHint",draft.sourceHint},
        {"bytes",double(draft.nativeBytes.size())},{"sha256",QString::fromLatin1(digest(hint+'\0'+draft.nativeBytes))}};
    const auto meta=QJsonDocument(header).toJson(QJsonDocument::Compact);
    if(meta.size()>MaxHeader||meta.size()+1+draft.nativeBytes.size()>MaxFileBytes){why=QStringLiteral("recovery envelope exceeds limit");return {};}
    why.clear();return meta+'\n'+draft.nativeBytes;
}
RecoveryRead parse(const QByteArray &data,OutputSchema schema){
    const auto split=data.indexOf('\n');
    if(split<=0||split>MaxHeader)return failure(QStringLiteral("invalid recovery header"));
    QJsonParseError error;const auto raw=data.left(split);
    const auto json=QJsonDocument::fromJson(raw,&error);
    if(error.error!=QJsonParseError::NoError||!json.isObject())return failure(QStringLiteral("invalid recovery JSON"));
    // The writer always emits canonical compact JSON. Reject duplicate
    // decoded keys, alternate encodings and unknown header fields.
    if(json.toJson(QJsonDocument::Compact)!=raw)return failure(QStringLiteral("noncanonical recovery header"));
    const auto h=json.object();
    if(h.size()!=4||h.value("magic").toString()!=QString::fromLatin1(Magic)||!h.value("sourceHint").isString()||
       !h.value("bytes").isDouble()||!h.value("sha256").isString())return failure(QStringLiteral("unsupported recovery header"));
    const auto hint=h.value("sourceHint").toString();const auto bytes=data.mid(split+1);
    if(!validHint(hint)||h.value("bytes").toDouble()!=double(bytes.size())||bytes.isEmpty()||
       h.value("sha256").toString()!=QString::fromLatin1(digest(hint.toUtf8()+'\0'+bytes)))
        return failure(QStringLiteral("recovery checksum or size mismatch"));
    if(decode(bytes,false,TextEncoding::Unicode,schema).kind!=Kind::Native)return failure(QStringLiteral("invalid recovery native payload"));
    RecoveryRead r;r.state=RecoveryState::Ready;r.draft={bytes,hint};return r;
}
}
RecoveryStore::RecoveryStore(const QString &directory,OutputSchema schema):schema_(schema),directory_(QDir::cleanPath(directory)){}
RecoveryStore::~RecoveryStore()=default;
bool RecoveryStore::safeDirectory()const{
    const QFileInfo info(directory_);
    return !directory_.isEmpty()&&QDir::isAbsolutePath(directory_)&&!info.isSymLink()&&info.isDir()&&info.canonicalFilePath()==directory_;
}
bool RecoveryStore::ownsLock()const{return lock_&&lock_->isLocked()&&safeDirectory();}
bool RecoveryStore::acquire(QString &why){
    if(ownsLock()){why.clear();return true;}
    if(lock_){why=QStringLiteral("recovery lock no longer valid");return false;}
    if(directory_.isEmpty()||!QDir::isAbsolutePath(directory_)){why=QStringLiteral("recovery directory must be absolute");return false;}
    QFileInfo before(directory_);
    if(before.isSymLink()||(before.exists()&&!before.isDir())||!QDir().mkpath(directory_)){why=QStringLiteral("cannot create recovery directory");return false;}
    QFileInfo after(directory_);const auto canonical=after.canonicalFilePath();
    if(after.isSymLink()||!after.isDir()||canonical.isEmpty()){why=QStringLiteral("invalid recovery directory");return false;}
    directory_=canonical;
#ifndef Q_OS_WIN
    // This directory is exclusively owned by the recovery feature.
    if(!QFile::setPermissions(directory_,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        why=QStringLiteral("cannot secure recovery directory");return false;
    }
#endif
    const auto lockPath=QDir(directory_).filePath("writer.lock");
    if(QFileInfo(lockPath).isSymLink()){why=QStringLiteral("recovery lock link refused");return false;}
    auto candidate=std::make_unique<QLockFile>(lockPath);
    // No age-only lock expiry while a legitimate long-running app is alive.
    // QLockFile still detects a dead local process when possible.
    candidate->setStaleLockTime(0);
    if(!candidate->tryLock(0)){why=QStringLiteral("recovery is in use by another instance or lock unavailable");return false;}
    slot_=QDir(directory_).filePath("draft.recovery");
    lock_=std::move(candidate);why.clear();return true;
}
RecoveryRead RecoveryStore::read()const{
    if(!ownsLock())return failure(QStringLiteral("recovery lock required"));
    const auto f=readFile(slot_);
    if(f.stamp.state==FileState::Missing){RecoveryRead r;r.state=RecoveryState::Missing;return r;}
    if(!f.ok())return failure(f.diagnostic);
    return parse(f.bytes,schema_);
}
bool RecoveryStore::checkpoint(const RecoveryDraft &draft,QString &why){
    if(!ownsLock()){why=QStringLiteral("recovery lock required");return false;}
    const auto bytes=envelope(draft,why,schema_);if(bytes.isEmpty())return false;
    const auto old=readFile(slot_);
    if(old.stamp.state==FileState::Error){why=old.diagnostic;return false;}
    // A corrupt old draft must not be silently replaced. User must decide
    // to discard it explicitly in the subsequent controller phase.
    if(old.ok()&&parse(old.bytes,schema_).state!=RecoveryState::Ready){why=QStringLiteral("existing recovery draft is corrupt; explicit discard required");return false;}
    if(old.ok()&&old.bytes==bytes){why.clear();return true;}
    const auto result=writeFileAtomic(old.stamp,bytes);
    if(!result.ok()){why=result.diagnostic;return false;}
    why.clear();return true;
}
bool RecoveryStore::discard(QString &why){
    if(!ownsLock()){why=QStringLiteral("recovery lock required");return false;}
    const QFileInfo info(slot_);
    // Never recursively delete, follow a link or touch a source path.
    if(info.isSymLink()||(info.exists()&&!info.isFile())){why=QStringLiteral("unsafe recovery slot");return false;}
    if(!info.exists()){why.clear();return true;}
    if(!QFile::remove(slot_)){why=QStringLiteral("cannot remove recovery draft");return false;}
    why.clear();return true;
}
}
