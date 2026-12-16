#pragma once
#include "playback.hpp"
#include "script_file.hpp"
#include <QDateTime>
#include <QJsonObject>
#include <QVector>
#include <QSet>
#include <optional>
namespace prompter::history {
constexpr int MaxRecords=500;
constexpr qsizetype MaxHistoryBytes=2*1024*1024;
enum class Result { Completed, Partial, Abandoned };
enum class Boundary { NaturalCompletion, Reset, ConfirmedReplacement, NormalQuit };
struct Record {
    QString id,name;
    QDateTime startedAt,endedAt;
    std::optional<double> initialEstimate;
    double movingSeconds=0,elapsedSeconds=0,startSpeed=0,endSpeed=0;
    bool finished=false,fromStart=false,manual=false,changed=false;
    Result result() const;
    bool valid() const;
    QJsonObject json() const;
    static bool fromJson(const QJsonObject &value,Record &out);
};
QString fileNameOnly(const QString &path);
// One capture per actual ReadingSession start transition. The owner calls
// finalize before reset/replacement, not on pause, and retains the immutable
// returned ID for retry. Replace Capture only at a verified new round.
class Capture {
public:
    bool begin(const Playback &p,const QString &path,const QDateTime &now);
    std::optional<Record> finalize(const Playback &p,Boundary boundary,const QDateTime &now);
    bool active() const {return pending_.has_value();}
private:
    std::optional<Record> pending_;
    bool consumed_=false;
};
struct Catalog {
    QVector<Record> records; // newest start time first, ID breaks ties
    bool valid() const;
    bool insert(const Record &record);
};
txt::EncodeResult encode(const Catalog &catalog);
bool decode(const QByteArray &bytes,Catalog &out,QString &diagnostic);
struct Read {
    Catalog catalog;
    QString diagnostic;
    bool ok() const{return diagnostic.isEmpty();}
};
// Caller prepares dedicated AppLocalDataLocation/history-v1 directory on
// a worker. Tests use QTemporaryDir. Never pass a user script path.
class Store {
public:
    explicit Store(const QString &directory):directory_(directory){}
    Read read() const;
    // Synchronous worker API. Immediate lock; identical ID is a no-op.
    bool append(const Record &record,QString &diagnostic) const;
    // Only delete against the exact snapshot confirmed by the operator.
    bool erase(const Catalog &expected,const QSet<QString> &ids,QString &diagnostic) const;
private:
    QString path() const;
    QString directory_;
};
}
