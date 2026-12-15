#pragma once
#include "script_file.hpp"
#include <memory>

class QLockFile;
namespace prompter::txt {
// Recovery has no authority over the source path. The payload is always
// validated native TXT; sourceHint is display metadata only.
struct RecoveryDraft {
    QByteArray nativeBytes;
    QString sourceHint;
};
enum class RecoveryState { Error, Missing, Ready };
struct RecoveryRead {
    RecoveryState state=RecoveryState::Error;
    RecoveryDraft draft;
    QString diagnostic;
};
// Single writer in an application-owned directory. No automatic deletion
// on destruction: a crash or ordinary scope exit must leave the last draft.
class RecoveryStore final {
public:
    // Geometry mode validates both native v1 and v2; exact payload bytes
    // are retained. Classic remains the default until live activation.
    explicit RecoveryStore(const QString &directory,OutputSchema schema=OutputSchema::Classic);
    ~RecoveryStore();
    RecoveryStore(const RecoveryStore &)=delete;
    RecoveryStore &operator=(const RecoveryStore &)=delete;
    bool acquire(QString &diagnostic);
    bool ownsLock()const;
    RecoveryRead read()const;
    bool checkpoint(const RecoveryDraft &draft,QString &diagnostic);
    bool discard(QString &diagnostic);
private:
    const OutputSchema schema_;
    QString directory_;
    QString slot_;
    std::unique_ptr<QLockFile> lock_;
    bool safeDirectory()const;
};
}
