#include "output_geometry.hpp"
#include <cmath>
#include <numeric>

namespace prompter::output {
namespace {
bool between(int n,int lo,int hi){return n>=lo&&n<=hi;}
bool opaqueColor(const QString &s){
    if(s.size()!=9||!s.startsWith(u'#')||s.mid(1,2).toUpper()!="FF")return false;
    for(qsizetype i=1;i<s.size();++i){
        const auto c=s.at(i).unicode();
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;
    }
    return true;
}
bool integer(const QJsonObject &o,const char *key,int &out,int lo,int hi){
    const auto v=o.value(key);if(!v.isDouble())return false;
    const auto n=v.toDouble();
    if(!std::isfinite(n)||n<lo||n>hi||std::floor(n)!=n)return false;
    out=int(n);return true;
}
}
bool Geometry::valid()const{
    return between(canvasHeight,180,2160)&&
        between(marginLeft,0,4000)&&between(marginRight,0,4000)&&marginLeft+marginRight<=8000&&
        between(marginTop,0,4000)&&between(marginBottom,0,4000)&&marginTop+marginBottom<=8000&&
        between(leadPosition,0,10000)&&opaqueColor(leadColor)&&between(leadOpacity,0,100)&&
        between(leadThicknessHalfPx,1,50)&&(startMode=="lead"||startMode=="custom")&&
        between(startPosition,0,12000)&&(endMode=="lead"||endMode=="top");
}
QJsonObject Geometry::json()const{
    return {{"canvasHeight",canvasHeight},{"marginLeft",marginLeft},{"marginRight",marginRight},
        {"marginTop",marginTop},{"marginBottom",marginBottom},{"leadPosition",leadPosition},
        {"leadVisible",leadVisible},{"leadColor",leadColor},{"leadOpacity",leadOpacity},
        {"leadThicknessHalfPx",leadThicknessHalfPx},{"startMode",startMode},
        {"startPosition",startPosition},{"endMode",endMode}};
}
std::optional<Geometry> Geometry::fromJson(const QJsonObject &o){
    Geometry g;
    // Exact size plus required typed keys rejects missing and unknown keys.
    if(o.size()!=13||!integer(o,"canvasHeight",g.canvasHeight,180,2160)||
        !integer(o,"marginLeft",g.marginLeft,0,4000)||!integer(o,"marginRight",g.marginRight,0,4000)||
        !integer(o,"marginTop",g.marginTop,0,4000)||!integer(o,"marginBottom",g.marginBottom,0,4000)||
        !integer(o,"leadPosition",g.leadPosition,0,10000)||!o.value("leadVisible").isBool()||
        !o.value("leadColor").isString()||!integer(o,"leadOpacity",g.leadOpacity,0,100)||
        !integer(o,"leadThicknessHalfPx",g.leadThicknessHalfPx,1,50)||!o.value("startMode").isString()||
        !integer(o,"startPosition",g.startPosition,0,12000)||!o.value("endMode").isString())return {};
    g.leadVisible=o.value("leadVisible").toBool();g.leadColor=o.value("leadColor").toString();
    g.startMode=o.value("startMode").toString();g.endMode=o.value("endMode").toString();
    return g.valid()?std::optional<Geometry>(g):std::nullopt;
}
std::optional<int> Geometry::heightForRatio(int width,int height){
    if(!between(width,1,8192)||!between(height,1,8192))return {};
    const int divisor=std::gcd(width,height);width/=divisor;height/=divisor;
    // Integer half-up rounding, bounded arithmetic.
    const int h=int((qint64(Width)*height+width/2)/width);
    return between(h,180,2160)?std::optional<int>(h):std::nullopt;
}
int Geometry::marginPixels(int dimension,int basisPoints){
    if(dimension<1||dimension>2160||!between(basisPoints,0,4000))return -1;
    return int((qint64(dimension)*basisPoints+5000)/10000);
}
}
