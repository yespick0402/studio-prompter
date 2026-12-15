#include "output_screen.hpp"
#include <QCryptographicHash>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <tuple>

namespace prompter::output {
namespace {
QString normalized(const QString &s){return s.trimmed().normalized(QString::NormalizationForm_C).toCaseFolded();}
QString safeLabel(QString s){
    for(qsizetype i=0;i<s.size();++i){const auto c=s.at(i).unicode();if(c<32||c==127||(c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069))s[i]=u' ';}
    return s.simplified().left(120);
}
bool validIdentity(const QString &s){
    if(s.size()!=66||(s.left(2)!="s:"&&s.left(2)!="w:"))return false;
    for(qsizetype i=2;i<s.size();++i){auto c=s.at(i).unicode();if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;}
    return true;
}
bool eligible(const ScreenInfo &s){return s.token!=0&&s.geometry.isValid();}
}
QString identity(const ScreenInfo &s){
    const auto serial=normalized(s.serial),vendor=normalized(s.manufacturer),model=normalized(s.model),name=normalized(s.name);
    // Common generic serial values do not establish physical identity.
    const bool strong=!serial.isEmpty()&&serial!="0"&&serial!="00000000"&&serial!="unknown"&&serial!="n/a"&&serial!="none";
    if(!strong&&name.isEmpty()&&vendor.isEmpty()&&model.isEmpty())return {};
    QByteArray bytes;
    const auto add=[&](const QString &v){const auto b=v.toUtf8();bytes+=QByteArray::number(b.size())+':'+b;};
    add(vendor);add(model);add(strong?serial:name);
    return (strong?QStringLiteral("s:"):QStringLiteral("w:"))+QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
}
QVector<ScreenInfo> orderedScreens(const QVector<ScreenInfo> &screens){
    // Reject ambiguous session tokens entirely; enumeration order is not
    // stable, and a token must identify exactly one current physical object.
    QSet<quint64> seen,duplicates;
    for(const auto &s:screens){if(seen.contains(s.token))duplicates.insert(s.token);seen.insert(s.token);}
    QVector<ScreenInfo> out;
    for(const auto &s:screens)if(eligible(s)&&!duplicates.contains(s.token))out.append(s);
    std::sort(out.begin(),out.end(),[](const auto &a,const auto &b){
        return std::make_tuple(!a.primary,a.geometry.x(),a.geometry.y(),a.name,a.token)<
               std::make_tuple(!b.primary,b.geometry.x(),b.geometry.y(),b.name,b.token);
    });
    return out;
}
Resolution resolve(const QVector<ScreenInfo> &screens,const Selection &choice){
    const auto available=orderedScreens(screens);
    if(choice.automatic){
        if(available.isEmpty())return {SelectionState::NoScreen,0};
        for(const auto &s:available)if(!s.primary)return {SelectionState::Ready,s.token};
        return {SelectionState::Ready,available.front().token};
    }
    // Explicit choice in the current session binds to a live token. If
    // removed, never silently rebind even if another device has equal ID.
    if(choice.token){
        for(const auto &s:available)if(s.token==choice.token){
            if(identity(s)==choice.identity)return {SelectionState::Ready,s.token};
            return {SelectionState::Invalid,0};
        }
        return {SelectionState::Missing,0};
    }
    if(!validIdentity(choice.identity))return {SelectionState::Invalid,0};
    quint64 match=0;
    for(const auto &s:available)if(identity(s)==choice.identity){
        if(match)return {SelectionState::Ambiguous,0};
        match=s.token;
    }
    if(!match)return {SelectionState::Missing,0};
    if(choice.requireConfirmation||choice.identity.startsWith("w:"))return {SelectionState::Confirm,0};
    return {SelectionState::Ready,match};
}
Selection choose(const ScreenInfo &s){return {false,identity(s),s.token};}
ActiveChange activeChange(const ScreenInfo &pinned,const QVector<ScreenInfo> &current){
    const auto ordered=orderedScreens(current);
    const auto it=std::find_if(ordered.cbegin(),ordered.cend(),[&](const ScreenInfo &s){return s.token==pinned.token;});
    if(it==ordered.cend())return ActiveChange::Missing;
    if(identity(*it)!=identity(pinned))return ActiveChange::Identity;
    if(it->geometry!=pinned.geometry)return ActiveChange::Geometry;
    const auto changed=[](double a,double b,double tolerance){
        const bool validA=std::isfinite(a)&&a>0,validB=std::isfinite(b)&&b>0;
        return validA!=validB||(validA&&std::abs(a-b)>tolerance);
    };
    if(changed(it->scale,pinned.scale,0.001))return ActiveChange::Scale;
    if(changed(it->refreshHz,pinned.refreshHz,0.1))return ActiveChange::Refresh;
    return ActiveChange::Stable;
}
QString serialize(const Selection &choice){
    if(choice.automatic)return QStringLiteral("auto");
    return validIdentity(choice.identity)?choice.identity:QStringLiteral("unresolved");
}
Selection deserialize(const QString &value){
    if(value=="auto")return {};
    return {false,validIdentity(value)?value:QString{},0};
}
QString label(const ScreenInfo &s,int number){
    auto name=safeLabel(s.name);const auto model=safeLabel(s.model);
    if(name.isEmpty())name=model;
    if(name.isEmpty())name=QStringLiteral("이름 없음");
    else if(!model.isEmpty()&&model!=name)name+=QStringLiteral(" / ")+model;
    const auto scale=std::isfinite(s.scale)&&s.scale>0?QString::number(s.scale*100,'f',0)+"%":QStringLiteral("미확인");
    const auto hz=std::isfinite(s.refreshHz)&&s.refreshHz>0?QString::number(s.refreshHz,'f',1)+"Hz":QStringLiteral("미확인");
    return QString::number(number)+QStringLiteral("번 · ")+name+(s.primary?QStringLiteral(" (주 모니터)"):QString{})+
        QStringLiteral(" · 논리 %1×%2 · 좌표 (%3, %4) · 배율 %5 · %6").arg(s.geometry.width()).arg(s.geometry.height()).arg(s.geometry.x()).arg(s.geometry.y()).arg(scale,hz);
}
}
