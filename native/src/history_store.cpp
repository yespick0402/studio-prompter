#include "history_store.hpp"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <utility>
namespace prompter::history {
namespace {
bool seconds(double n){return std::isfinite(n)&&n>=0;}
bool speed(double n){return std::isfinite(n)&&n>=-100&&n<=100;}
bool newer(const Record &a,const Record &b){return a.startedAt==b.startedAt?a.id>b.id:a.startedAt>b.startedAt;}
QString status(Result r){
    switch(r){
    case Result::Completed:return QStringLiteral("completed");
    case Result::Partial:return QStringLiteral("partial");
    case Result::Abandoned:return QStringLiteral("abandoned");
    }
    return {};
}
QString timestamp(const QDateTime &t){return t.toUTC().toString(Qt::ISODateWithMs);}
bool validTime(const QDateTime &t){return t.isValid()&&timestamp(t).size()==24;}
bool validName(const QString &n){
    if(n.trimmed().isEmpty()||n.size()>255||n=="."||n==".."||n.contains(u'/')||n.contains(u'\\')||(n.size()>=2&&n.at(1)==u':'&&n.at(0).isLetter()))return false;
    for(const auto c:n)if(c.category()==QChar::Other_Control||c.category()==QChar::Separator_Line||c.category()==QChar::Separator_Paragraph)return false;
    return QString::fromUtf8(n.toUtf8())==n;
}
struct DiskRead {Read value;txt::FileStamp stamp;};
DiskRead readDisk(const QString &path){
    DiskRead d;
    if(path.isEmpty()){d.value.diagnostic=QStringLiteral("invalid history directory");return d;}
    const QFileInfo info(path);
    if(info.exists()&&info.size()>MaxHistoryBytes){d.value.diagnostic=QStringLiteral("history exceeds size limit");return d;}
    const auto f=txt::readFile(path);d.stamp=f.stamp;d.value.diagnostic=f.diagnostic;
    if(f.stamp.state==txt::FileState::Present)decode(f.bytes,d.value.catalog,d.value.diagnostic);
    return d;
}
}
QString fileNameOnly(const QString &path){
    QString n=path;n.replace(u'\\',u'/');n=n.section(u'/',-1);
    if(n.size()>=2&&n.at(1)==u':'&&n.at(0).isLetter())n.remove(0,2);
    for(qsizetype i=0;i<n.size();++i){
        const auto c=n.at(i);
        if(c.category()==QChar::Other_Control||c.category()==QChar::Separator_Line||c.category()==QChar::Separator_Paragraph)n[i]=u'_';
    }
    if(n.size()>255){int count=255;if(n.at(count-1).isHighSurrogate()&&n.at(count).isLowSurrogate())--count;n.truncate(count);}
    return validName(n)?n:QStringLiteral("제목 없음");
}
Result Record::result()const{
    if(!finished)return Result::Abandoned;
    return fromStart&&!manual&&!changed?Result::Completed:Result::Partial;
}
bool Record::valid()const{
    const QUuid uuid(id);
    return !uuid.isNull()&&uuid.toString(QUuid::WithoutBraces)==id&&validName(name)&&validTime(startedAt)&&validTime(endedAt)&&
        (!initialEstimate||seconds(*initialEstimate))&&seconds(movingSeconds)&&seconds(elapsedSeconds)&&elapsedSeconds>0&&
        movingSeconds<=elapsedSeconds&&speed(startSpeed)&&speed(endSpeed);
}
QJsonObject Record::json()const{
    return {{"id",id},{"name",name},{"startedAt",timestamp(startedAt)},{"endedAt",timestamp(endedAt)},
        {"initialEstimate",initialEstimate?QJsonValue(*initialEstimate):QJsonValue(QJsonValue::Null)},
        {"movingSeconds",movingSeconds},{"elapsedSeconds",elapsedSeconds},{"startSpeed",startSpeed},{"endSpeed",endSpeed},
        {"finished",finished},{"fromStart",fromStart},{"manual",manual},{"changed",changed},{"status",status(result())}};
}
bool Record::fromJson(const QJsonObject &o,Record &out){
    if(o.size()!=14)return false;
    for(const auto k:{"id","name","startedAt","endedAt","status"})if(!o.value(k).isString())return false;
    for(const auto k:{"movingSeconds","elapsedSeconds","startSpeed","endSpeed"})if(!o.value(k).isDouble())return false;
    for(const auto k:{"finished","fromStart","manual","changed"})if(!o.value(k).isBool())return false;
    const auto estimate=o.value("initialEstimate");
    if(!estimate.isDouble()&&!estimate.isNull())return false;
    Record v;v.id=o.value("id").toString();v.name=o.value("name").toString();
    v.startedAt=QDateTime::fromString(o.value("startedAt").toString(),Qt::ISODateWithMs);
    v.endedAt=QDateTime::fromString(o.value("endedAt").toString(),Qt::ISODateWithMs);
    if(timestamp(v.startedAt)!=o.value("startedAt").toString()||timestamp(v.endedAt)!=o.value("endedAt").toString())return false;
    if(estimate.isDouble())v.initialEstimate=estimate.toDouble();
    v.movingSeconds=o.value("movingSeconds").toDouble();v.elapsedSeconds=o.value("elapsedSeconds").toDouble();
    v.startSpeed=o.value("startSpeed").toDouble();v.endSpeed=o.value("endSpeed").toDouble();
    v.finished=o.value("finished").toBool();v.fromStart=o.value("fromStart").toBool();
    v.manual=o.value("manual").toBool();v.changed=o.value("changed").toBool();
    if(!v.valid()||o.value("status").toString()!=status(v.result()))return false;
    out=v;return true;
}
bool Capture::begin(const Playback &p,const QString &path,const QDateTime &now){
    if(pending_||consumed_||!p.reading().started||p.reading().finished||!validTime(now))return false;
    Record v;v.id=QUuid::createUuid().toString(QUuid::WithoutBraces);v.name=fileNameOnly(path);
    v.startedAt=now.toUTC();v.initialEstimate=p.estimate().total;v.startSpeed=p.speed();pending_=v;return true;
}
std::optional<Record> Capture::finalize(const Playback &p,Boundary boundary,const QDateTime &now){
    const auto &s=p.reading();
    if(!pending_||!s.started||(boundary==Boundary::NaturalCompletion&&!s.finished))return {};
    auto v=*pending_;pending_.reset();consumed_=true;
    v.endedAt=now.toUTC();v.endSpeed=p.speed();v.movingSeconds=s.movingSeconds;v.elapsedSeconds=s.elapsedSeconds;
    v.finished=s.finished;v.fromStart=s.fromStart;v.manual=s.manual;v.changed=s.changed;
    if(!v.valid())return {}; // includes unmeasured immediate start/reset
    return v;
}
bool Catalog::valid()const{
    if(records.size()>MaxRecords)return false;
    QSet<QString> ids;
    for(qsizetype i=0;i<records.size();++i){
        const auto &v=records.at(i);
        if(!v.valid()||ids.contains(v.id)||(i>0&&!newer(records.at(i-1),v)))return false;
        ids.insert(v.id);
    }
    return true;
}
bool Catalog::insert(const Record &record){
    if(!record.valid())return false;
    for(const auto &v:records)if(v.id==record.id)return v.json()==record.json();
    records.append(record);std::sort(records.begin(),records.end(),newer);
    if(records.size()>MaxRecords)records.resize(MaxRecords);
    return true;
}
txt::EncodeResult encode(const Catalog &catalog){
    if(!catalog.valid())return {{},QStringLiteral("invalid history catalog")};
    QJsonArray rows;for(const auto &v:catalog.records)rows.append(v.json());
    const auto bytes=QJsonDocument(QJsonObject{{"format","studio-prompter-history"},{"version",1},{"records",rows}}).toJson(QJsonDocument::Compact);
    if(bytes.size()>MaxHistoryBytes)return {{},QStringLiteral("history exceeds size limit")};
    return {bytes,{}};
}
bool decode(const QByteArray &bytes,Catalog &out,QString &why){
    why.clear();
    if(bytes.isEmpty()||bytes.size()>MaxHistoryBytes){why=QStringLiteral("invalid history size");return false;}
    QJsonObject root;
    if(!txt::readStrictJsonObject(bytes,root,why))return false;
    if(root.size()!=3||root.value("format")!="studio-prompter-history"||root.value("version")!=QJsonValue(1)||!root.value("records").isArray()){
        why=QStringLiteral("unsupported history format");return false;
    }
    const auto rows=root.value("records").toArray();
    if(rows.size()>MaxRecords){why=QStringLiteral("history exceeds record limit");return false;}
    Catalog candidate;
    for(const auto &row:rows){
        Record v;
        if(!row.isObject()||!Record::fromJson(row.toObject(),v)){why=QStringLiteral("invalid history record");return false;}
        candidate.records.append(v);
    }
    if(!candidate.valid()){why=QStringLiteral("duplicate or unordered history records");return false;}
    out=std::move(candidate);return true;
}
QString Store::path()const{
    if(directory_.isEmpty())return {};
    const QFileInfo directory(directory_);
    if(directory.isSymLink()||!directory.isDir())return {};
    const auto canonical=directory.canonicalFilePath();
    return canonical.isEmpty()?QString():QDir(canonical).filePath(QStringLiteral("records.json"));
}
Read Store::read()const{return readDisk(path()).value;}
bool Store::append(const Record &record,QString &why)const{
    why.clear();const auto target=path();
    if(target.isEmpty()||!record.valid()){why=QStringLiteral("invalid history directory or record");return false;}
    const auto lockPath=target+QStringLiteral(".lock");
    if(QFileInfo(lockPath).isSymLink()){why=QStringLiteral("invalid history lock");return false;}
    QLockFile lock(lockPath);lock.setStaleLockTime(0);
    if(!lock.tryLock(0)){why=QStringLiteral("history store busy");return false;}
    auto current=readDisk(target);
    if(!current.value.ok()){why=current.value.diagnostic;return false;}
    auto &catalog=current.value.catalog;
    for(const auto &old:catalog.records)if(old.id==record.id){
        if(old.json()==record.json())return true;
        why=QStringLiteral("conflicting history ID");return false;
    }
    if(!catalog.insert(record)){why=QStringLiteral("invalid history record");return false;}
    const auto encoded=encode(catalog);
    if(!encoded.ok()){why=encoded.diagnostic;return false;}
    const auto written=txt::writeFileAtomic(current.stamp,encoded.bytes);
    if(!written.ok()){why=written.diagnostic;return false;}
    return true;
}
bool Store::erase(const Catalog &expected,const QSet<QString> &ids,QString &why)const{
    why.clear();const auto target=path();
    if(target.isEmpty()||!expected.valid()||ids.isEmpty()){why=QStringLiteral("invalid history deletion");return false;}
    const auto lockPath=target+QStringLiteral(".lock");
    if(QFileInfo(lockPath).isSymLink()){why=QStringLiteral("invalid history lock");return false;}
    QLockFile lock(lockPath);lock.setStaleLockTime(0);
    if(!lock.tryLock(0)){why=QStringLiteral("history store busy");return false;}
    const auto current=readDisk(target);
    if(!current.value.ok()){why=current.value.diagnostic;return false;}
    const auto old=encode(current.value.catalog),observed=encode(expected);
    if(!old.ok()||!observed.ok()||old.bytes!=observed.bytes){why=QStringLiteral("history changed; refresh and confirm again");return false;}
    Catalog candidate;qsizetype removed=0;
    for(const auto &row:expected.records){
        if(ids.contains(row.id))++removed;else candidate.records.append(row);
    }
    if(removed!=ids.size()){why=QStringLiteral("unknown history ID");return false;}
    const auto encoded=encode(candidate);
    if(!encoded.ok()){why=encoded.diagnostic;return false;}
    const auto written=txt::writeFileAtomic(current.stamp,encoded.bytes);
    if(!written.ok()){why=written.diagnostic;return false;}
    return true;
}
}
