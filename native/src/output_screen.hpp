#pragma once
#include <QString>
#include <QRect>
#include <QVector>
#include <QtGlobal>

namespace prompter::output {
// Logical desktop coordinates, not assumed positive or physical pixels.
// token is a process-local screen lifetime identifier, never persisted.
struct ScreenInfo {
    quint64 token=0;
    QString name,manufacturer,model,serial;
    QRect geometry,availableGeometry;
    double scale=0,refreshHz=0;
    bool primary=false;
};
struct Selection {
    bool automatic=true;
    QString identity;
    quint64 token=0;
    bool requireConfirmation=false;
};
enum class SelectionState { Ready,NoScreen,Missing,Ambiguous,Confirm,Invalid };
struct Resolution {
    SelectionState state=SelectionState::Invalid;
    quint64 token=0;
    bool ready()const{return state==SelectionState::Ready&&token!=0;}
};
// Strong serial-backed or weaker name/vendor/model identity, never geometry
// alone. Weak identifiers cannot authorize a target on a later launch.
QString identity(const ScreenInfo &screen);
QVector<ScreenInfo> orderedScreens(const QVector<ScreenInfo> &screens);
Resolution resolve(const QVector<ScreenInfo> &screens,const Selection &choice);
Selection choose(const ScreenInfo &screen);
// Active output contract is stricter than remembered monitor identity.
// Geometry (including desktop origin), scale or refresh changes require a
// deliberate restart; taskbar/Dock work-area and unrelated displays do not.
enum class ActiveChange { Stable, Missing, Identity, Geometry, Scale, Refresh };
ActiveChange activeChange(const ScreenInfo &pinned,const QVector<ScreenInfo> &current);
QString serialize(const Selection &choice);
Selection deserialize(const QString &value);
QString label(const ScreenInfo &screen,int number);
}
