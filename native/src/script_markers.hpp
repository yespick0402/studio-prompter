#pragma once
#include <QString>
#include <QVector>
#include <QHash>
#include <optional>

namespace prompter::markers {
// UTF-16 offsets in the unchanged document. ASCII digits only, exactly
// matching legacy #digits. Leading zeroes are significant identifiers.
struct Marker {
    QString number;
    int offset=0,length=0;
};
class Index {
public:
    static Index scan(const QString &text);
    const QVector<Marker> &entries()const{return entries_;}
    int count(const QString &number)const{return counts_.value(number,0);}
    // Legacy navigation chooses first in document order. The caller must
    // surface duplicates, never silently select a later occurrence.
    std::optional<Marker> first(const QString &number)const;
private:
    QVector<Marker> entries_;
    QHash<QString,int> first_,counts_;
};
// Pure input state: controller supplies monotonic milliseconds. Never
// uses wall-clock time, timers, widgets or changes the document.
class JumpInput {
public:
    static constexpr qint64 TimeoutMs=2000;
    static constexpr int MaxDigits=64;
    bool append(QChar digit,qint64 now);
    bool expire(qint64 now);
    void cancel(){digits_.clear();last_=0;}
    std::optional<QString> submit(qint64 now);
    const QString &digits()const{return digits_;}
    qint64 remaining(qint64 now)const;
private:
    QString digits_;
    qint64 last_=0;
};
}
