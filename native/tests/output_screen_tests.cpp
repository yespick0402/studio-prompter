#include "output_screen.hpp"
#include <QCoreApplication>
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace prompter::output;
static int checks=0;
static void check(bool ok,const char *name){if(!ok)throw std::runtime_error(name);++checks;std::cout<<"PASS "<<name<<"\n";}
static ScreenInfo screen(quint64 token,const QString &name,const QString &serial,QRect geometry,bool primary=false){
    ScreenInfo s;s.token=token;s.name=name;s.manufacturer="Vendor";s.model="Model";s.serial=serial;s.geometry=geometry;s.availableGeometry=geometry.adjusted(0,0,0,-40);s.scale=1;s.refreshHz=60;s.primary=primary;return s;
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        const auto main=screen(1,"Main","A",{0,0,1920,1080},true);
        auto left=screen(2,"Left","B",{-2560,0,2560,1440});left.scale=1.5;left.refreshHz=144;
        auto top=screen(3,"Top","C",{0,-1080,1920,1080});top.scale=2;
        check(resolve({},{}).state==SelectionState::NoScreen,"zero screens unavailable");
        check(resolve({main},{}).token==1,"single primary auto");
        check(resolve({main,left},{}).token==2,"auto prefers secondary");
        check(resolve({top,main,left},{}).token==2&&resolve({left,top,main},{}).token==2,"three screens deterministic independent enumeration");
        check(orderedScreens({top,left,main}).front().token==1,"primary listed first");
        check(resolve({main,top},{}).token==3,"vertical negative coordinate secondary");
        check(resolve({top},{}).token==3,"no primary flag valid fallback");
        auto invalid=left;invalid.geometry={};check(resolve({main,invalid},{}).token==1,"invalid geometry excluded");
        auto zero=left;zero.token=0;check(orderedScreens({zero,main}).size()==1,"invalid zero token excluded");
        auto duplicated=left;duplicated.name="another";check(orderedScreens({left,duplicated,main}).size()==1,"duplicate session tokens excluded");
        const auto explicitLeft=choose(left);
        check(resolve({main,left,top},explicitLeft).token==2,"explicit live choice");
        check(resolve({main,top},explicitLeft).state==SelectionState::Missing,"removed explicit never falls back");
        auto replacement=left;replacement.token=9;
        check(resolve({main,replacement},explicitLeft).state==SelectionState::Missing,"same identity replacement not silently rebound");
        auto moved=left;moved.geometry={1920,0,1707,960};moved.scale=2;moved.refreshHz=75;moved.name="Renamed connector";
        check(identity(moved)==identity(left)&&resolve({main,moved},explicitLeft).token==2,"serial identity independent geometry DPI name");
        auto different=left;different.serial="OTHER";
        check(resolve({main,different},explicitLeft).state==SelectionState::Invalid,"live token identity mismatch refused");
        const auto remembered=deserialize(serialize(explicitLeft));
        check(!remembered.automatic&&!remembered.token&&resolve({main,replacement},remembered).token==9,"unique serial remembered across session");
        check(resolve({main,left,replacement},remembered).state==SelectionState::Ambiguous,"duplicate serial remembered choice ambiguous");
        auto unresolved=remembered;unresolved.requireConfirmation=true;
        check(resolve({main,replacement},unresolved).state==SelectionState::Confirm,"previously missing or ambiguous remembered choice requires explicit confirmation");
        check(resolve({main,left,replacement},choose(replacement)).token==9,"explicit live selection resolves duplicates");
        auto weak=left;weak.serial.clear();
        check(identity(weak).startsWith("w:")&&resolve({main,weak},choose(weak)).ready(),"serial absent allows explicit live choice");
        check(resolve({main,weak},deserialize(serialize(choose(weak)))).state==SelectionState::Confirm,"weak remembered choice requires confirmation");
        auto generic=weak;generic.serial="00000000";check(identity(generic)==identity(weak),"generic serial treated weak");
        auto weakTwin=weak;weakTwin.token=99;
        check(resolve({weak,weakTwin},deserialize(serialize(choose(weak)))).state==SelectionState::Ambiguous,"identical weak devices ambiguous across launch");
        ScreenInfo anonymous=weak;anonymous.name.clear();anonymous.manufacturer.clear();anonymous.model.clear();
        check(identity(anonymous).isEmpty()&&resolve({anonymous},choose(anonymous)).ready(),"anonymous explicit session choice");
        check(resolve({anonymous},deserialize(serialize(choose(anonymous)))).state==SelectionState::Invalid,"anonymous choice not automatically restored");
        check(serialize({})=="auto"&&deserialize("auto").automatic,"auto preference roundtrip");
        check(!deserialize("corrupt").automatic&&resolve({main},deserialize("corrupt")).state==SelectionState::Invalid,"malformed preference fails closed");
        check(label(left,2).contains("-2560")&&label(left,2).contains("150%")&&label(left,2).contains("144.0Hz"),"logical negative coordinate scale refresh label");
        auto unknown=main;unknown.scale=std::numeric_limits<double>::quiet_NaN();unknown.refreshHz=0;unknown.name="A\nB";
        check(!label(unknown,1).contains('\n')&&label(unknown,1).contains(QStringLiteral("미확인")),"unreported data and unsafe label characters");
        check(activeChange(left,{main,left,top})==ActiveChange::Stable,"pinned active screen stable with unrelated addition");
        check(activeChange(left,{main,top})==ActiveChange::Missing,"active screen unplugged");
        check(activeChange(left,{main,replacement})==ActiveChange::Missing,"replacement same identity never active rebind");
        check(activeChange(left,{main,different})==ActiveChange::Identity,"active identity changed");
        check(activeChange(left,{main,moved})==ActiveChange::Geometry,"active origin resolution change stops");
        auto scaled=left;scaled.scale=2;check(activeChange(left,{scaled})==ActiveChange::Scale,"active DPI change stops");
        auto refreshed=left;refreshed.refreshHz=60;check(activeChange(left,{refreshed})==ActiveChange::Refresh,"active refresh change stops");
        auto workArea=left;workArea.availableGeometry.adjust(0,0,0,-50);workArea.primary=true;workArea.refreshHz+=.04;
        check(activeChange(left,{workArea})==ActiveChange::Stable,"work area primary flag and minor reported refresh jitter do not stop");
        auto unknownHz=left;unknownHz.refreshHz=0;check(activeChange(left,{unknownHz})==ActiveChange::Refresh,"reported refresh lost");
        auto unknownBoth=unknownHz;unknownBoth.refreshHz=std::numeric_limits<double>::quiet_NaN();
        check(activeChange(unknownHz,{unknownBoth})==ActiveChange::Stable,"both unknown refresh stable");
        check(activeChange(left,{left,duplicated})==ActiveChange::Missing,"duplicate live token rejected by active contract");
        std::cout<<"OUTPUT_SCREEN_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"OUTPUT_SCREEN_FAIL "<<e.what()<<"\n";return 1;}
}
