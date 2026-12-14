#include "script_txt.hpp"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <iostream>
#include <stdexcept>
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static const QByteArray compact=QStringLiteral("\n\n--- [프롬프터 설정값] ---\n").toUtf8();
static const QByteArray old="\n\n=== [STUDIO_PROMPTER_PROJECT_SETTINGS_DO_NOT_EDIT_BELOW] ===\n";
static QByteArray fixture(const QString &body,const QJsonObject &meta,bool older=false){
    return body.toUtf8()+(older?old:compact)+QJsonDocument(meta).toJson(QJsonDocument::Compact);
}
static QJsonObject config(){
    // Source-derived from main 65b6b95 index.html defaultConfig and writer.
    return {{"fontFamily","'Pretendard', 'Malgun Gothic', sans-serif"},{"fontWeight","700"},{"fontSize",90},{"letterSpacing",8},{"lineHeight",1.5},{"paraGap",.3},{"textColor","#ff2222"},{"bgColor","#123456"},{"textAlign","center"},{"canvasWidth",1920},{"canvasHeight",1080},{"selectedScreenIdx","default"},{"hotkeys",QJsonObject{{"playPause","Space"}}}};
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        const auto body=QStringLiteral("\n한글 English 😀\n\n끝 \t\n");
        auto c=config();auto b=fixture(body,QJsonObject{{"c",c}});
        auto d=importLegacy(b);
        check(d.kind==Kind::LegacyConverted&&d.ok()&&d.script.text==body,"compact c exact authoritative body");
        check(d.script.settings.has_value(),"legacy settings present");
        auto s=*d.script.settings;auto f=s.value("defaultStyle").toObject();
        check(f.value("fontSize").toInt()==45&&f.value("spacing").toDouble()==4,"1920 to 960 reference scale");
        check(f.value("weight").toInt()==700&&f.value("fontFamilies").toArray()==QJsonArray{QStringLiteral("Pretendard"),QStringLiteral("Malgun Gothic"),QStringLiteral("sans-serif")},"legacy weight and CSS font family list");
        check(f.value("foreground").toString()=="#FFFF2222"&&s.value("background").toString()=="#FF123456","legacy colors distinct");
        check(s.value("rowFactor").toDouble()==1.5&&s.value("blankFactor").toDouble()==.3&&s.value("alignment").toString()=="center","legacy row blank alignment");
        check(d.diagnostic.contains("selectedScreenIdx")&&d.diagnostic.contains("hotkeys")&&!s.contains("hotkeys"),"device and shortcuts ignored with warning");
        auto native=encode(d.script,true);auto rd=decode(native.bytes);
        check(native.ok()&&rd.kind==Kind::Native&&rd.script.text==body&&rd.script.settings==d.script.settings,"converted value native roundtrip");
        check(importLegacy(fixture(body,QJsonObject{{"config",c}})).kind==Kind::LegacyConverted,"compact config alias");
        check(importLegacy(fixture(body,QJsonObject{{"config",c}},true)).kind==Kind::LegacyConverted,"older delimiter config");
        check(importLegacy(fixture(body,QJsonObject{{"c",c}},true)).kind==Kind::Error,"old c not accepted");
        auto empty=importLegacy(fixture(QString(),QJsonObject{{"c",QJsonObject{}}}));
        check(empty.ok()&&empty.script.text.isEmpty()&&empty.script.settings->value("defaultStyle").toObject().value("weight").toInt()==700,"empty script and actual legacy defaults");
        auto bad=importLegacy(fixture(body,QJsonObject{{"c",QJsonObject{{"fontSize",999},{"letterSpacing",-100},{"lineHeight",20},{"paraGap",-2},{"textColor","url(file:///x)"},{"fontFamily","url(x)"},{"fontWeight","bad"}}}}));
        check(bad.ok()&&bad.diagnostic.contains("fontSize")&&bad.diagnostic.contains("letterSpacing")&&bad.diagnostic.contains("lineHeight")&&bad.diagnostic.contains("paraGap")&&bad.diagnostic.contains("textColor")&&bad.diagnostic.contains("fontFamily")&&bad.diagnostic.contains("fontWeight")&&encode(bad.script,true).ok(),"unsupported values reported not clamped");
        c.insert("canvasWidth",1280);c.insert("canvasHeight",720);c.insert("fontSize",60);c.insert("letterSpacing",4);c.insert("textAlign","right");
        d=importLegacy(fixture(body,QJsonObject{{"c",c}}));f=d.script.settings->value("defaultStyle").toObject();
        check(f.value("fontSize").toInt()==45&&f.value("spacing").toDouble()==3&&d.script.settings->value("alignment").toString()=="right","nondefault reference width");
        c.insert("canvasHeight",1024);check(importLegacy(fixture(body,QJsonObject{{"c",c}})).diagnostic.contains("aspect differs"),"aspect warning");
        auto edited=importLegacy(fixture(body,QJsonObject{{"c",c},{"h","<span style=\"color:red\">old</span>"},{"p","old"}}));
        check(edited.ok()&&edited.script.text==body&&edited.script.characterRuns.isEmpty()&&edited.diagnostic.contains("body changed"),"changed legacy body wins");
        auto partial=importLegacy(fixture(body,QJsonObject{{"c",c},{"h","<script>throw 1</script>"},{"p",body}}));
        check(partial.ok()&&partial.script.text==body&&partial.script.characterRuns.isEmpty()&&partial.diagnostic.contains("pending"),"HTML never executed or imported at C1");
        check(importLegacy(fixture(body,QJsonObject{{"c",c},{"h","<b>x</b>"}})).kind==Kind::Error,"incomplete HTML pair");
        check(importLegacy(fixture(body,QJsonObject{{"c",c},{"config",c}})).kind==Kind::Error,"ambiguous config alias");
        check(importLegacy(fixture(body,QJsonObject{{"c",false}})).kind==Kind::Error,"invalid config type");
        check(importLegacy(body.toUtf8()+compact+"{\"c\":{},\"c\":{}}").kind==Kind::Error,"duplicate metadata keys");
        check(importLegacy(body.toUtf8()+compact+"{\"c\":").kind==Kind::Error,"truncated metadata");
        check(importLegacy(body.toUtf8()+compact+"{\"c\":{},\"unknown\":1}").kind==Kind::Error,"unknown root data");
        check(importLegacy(body.toUtf8()).kind==Kind::Error,"no marker rejected by explicit legacy import");
        auto collision=body+QString::fromUtf8(compact)+QStringLiteral("{not a footer}")+QString::fromUtf8(old)+QStringLiteral("literal text");
        check(importLegacy(fixture(collision,QJsonObject{{"c",config()}})).script.text==collision,"earlier marker collision preserves body");
        auto crlf=b;crlf.replace("\n","\r\n");check(importLegacy(crlf).script.text==body,"legacy CRLF");
        check(importLegacy(QByteArray::fromHex("efbbbf")+b).script.text==body,"legacy BOM");
        check(decode(b).kind==Kind::LegacyNeedsConversion&&decode(b,true).script.text.toUtf8()==b,"existing native router and explicit plain unchanged");
        std::cout<<"LEGACY_TXT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"LEGACY_TXT_FAIL "<<e.what()<<"\n";return 1;}
}
