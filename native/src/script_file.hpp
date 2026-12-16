#pragma once
#include "script_txt.hpp"
#include <QString>
#include <QByteArray>
#include <QDateTime>

namespace prompter::txt {
// File identity is the exact bytes plus normalized absolute path, not just
// a timestamp. Missing is distinct from a failed read.
enum class FileState { Error, Missing, Present };
struct FileStamp {
    FileState state=FileState::Error;
    QString path;
    QByteArray sha256;
    qint64 size=0;
};
struct FileRead {
    FileStamp stamp;
    QByteArray bytes;
    QString diagnostic;
    bool ok() const {return stamp.state==FileState::Present&&diagnostic.isEmpty();}
};
enum class WriteStatus { Error, Conflict, Written };
struct FileWrite {
    WriteStatus status=WriteStatus::Error;
    FileStamp stamp;
    QString diagnostic;
    bool ok() const {return status==WriteStatus::Written;}
};
// Bounded regular files only; refuse symbolic links, directories and
// unreadable paths. Missing is a valid snapshot for a new destination.
FileRead readFile(const QString &path);
QString suggestedScriptName(const QString &body,const QDateTime &localTime);
bool sameStamp(const FileStamp &a,const FileStamp &b);
// Write only against an explicitly observed destination. QSaveFile never
// falls back to direct write. Recheck immediately before commit.
// This is optimistic conflict detection, not a cross-process file lock.
FileWrite writeFileAtomic(const FileStamp &expected,const QByteArray &bytes);
}
