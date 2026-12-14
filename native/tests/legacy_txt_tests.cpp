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
        check(partial.ok()&&partial.script.text==body&&partial.script.characterRuns.isEmpty()&&partial.diagnostic.contains("unsafe"),"HTML never executed; unsafe partial rejected");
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

        auto rich=[](const QString &t,const QString &h){
            return importLegacy(fixture(t,QJsonObject{{"c",config()},{"h",h},{"p",t}}));
        };
        const auto nested=rich(QStringLiteral("가😀나다\n끝"),QStringLiteral("<span class=\"partial-token\" style=\"color: rgb(255, 0, 0); font-weight: 400;\" data-p-fontsize=\"100px\">가<span data-p-letterspacing=\"8px\" style=\"background-color: rgb(255, 255, 0);\">😀</span>나</span>다<br>끝"));
        check(nested.ok()&&nested.script.text==QStringLiteral("가😀나다\n끝")&&nested.script.characterRuns.size()==3,"nested styles and UTF16 runs");
        const auto rr=nested.script.characterRuns;
        check(rr[0].start==0&&rr[0].length==1&&rr[0].style.value("foreground")=="#FFFF0000"&&rr[0].style.value("fontSize").toInt()==50&&rr[0].style.value("weight").toInt()==400,"outer legacy style");
        check(rr[1].start==1&&rr[1].length==2&&rr[1].style.value("spacing").toDouble()==4&&rr[1].style.value("highlight")=="#FFFFFF00"&&rr[1].style.value("foreground")=="#FFFF0000","nested emoji inherits and overrides");
        check(rr[2].start==3&&rr[2].length==1&&!rr[2].style.contains("highlight"),"nested style ends at exact offset");
        auto nenc=encode(nested.script,true);auto nrd=decode(nenc.bytes);
        check(nenc.ok()&&nrd.kind==Kind::Native&&nrd.script.characterRuns.size()==3&&nrd.script.characterRuns[1].style==rr[1].style,"converted partial styles native roundtrip");
        auto paragraphs=rich(QStringLiteral("첫\n\n둘"),QStringLiteral("<div data-p-lineheight=\"2\" style=\"text-align: right;\">첫</div><div data-p-lineheight=\"3\"><br></div><p align=\"left\">둘</p>"));
        check(paragraphs.ok()&&paragraphs.script.paragraphs.size()==3,"DIV P BR exact legacy text and empty paragraph");
        check(paragraphs.script.paragraphs[0].index==0&&paragraphs.script.paragraphs[0].style.value("rowFactor").toDouble()==2&&paragraphs.script.paragraphs[0].style.value("alignment")=="right","full paragraph row and align");
        check(paragraphs.script.paragraphs[1].index==1&&paragraphs.script.paragraphs[1].style.value("rowFactor").toDouble()==3&&paragraphs.script.paragraphs[2].style.value("alignment")=="left","empty and final paragraph overrides");
        auto mixed=rich(QStringLiteral("AB"),QStringLiteral("<span data-p-lineheight=\"2\" data-p-align=\"right\" style=\"color: #ff0000;\">A</span>B"));
        check(mixed.ok()&&mixed.script.paragraphs.isEmpty()&&mixed.script.characterRuns.size()==1&&mixed.diagnostic.contains("mixed inline line-height")&&mixed.diagnostic.contains("mixed inline alignment"),"mixed paragraph properties warn without widening selection");
        auto ent=rich(QStringLiteral("<>&\" \u00a0😀"),QStringLiteral("<b>&lt;&gt;&amp;&quot; &nbsp;&#x1f600;</b>"));
        check(ent.ok()&&ent.script.characterRuns.size()==1&&ent.script.characterRuns[0].length==ent.script.text.size(),"entity decoding including emoji and NBSP");
        auto decorations=rich(QStringLiteral("ABC"),QStringLiteral("<span style=\"font-family: 'Test Font', sans-serif; font-style: italic; text-decoration: underline line-through; background-color: rgba(1, 2, 3, 0.5);\">ABC</span>"));
        check(decorations.ok()&&decorations.script.characterRuns.size()==1&&decorations.script.characterRuns[0].style.value("italic").toBool()&&decorations.script.characterRuns[0].style.value("underline").toBool()&&decorations.script.characterRuns[0].style.value("strike").toBool()&&decorations.script.characterRuns[0].style.value("highlight")=="#80010203","decorations family alpha color");
        auto gap=rich(QStringLiteral("A\n\nB"),QStringLiteral("A<br><span data-no-para-gap=\"true\"><br></span>B"));
        check(gap.ok()&&gap.script.paragraphs.isEmpty()&&gap.diagnostic.contains("data-no-para-gap"),"obsolete blank exclusion warned not reintroduced");
        for(const auto &html:{QStringLiteral("<span style=\"color:red\">wrong</span>"),QStringLiteral("<span style=\"color:red\">A</span><img src=\"file:///tmp/x\">"),QStringLiteral("<span onclick=\"alert(1)\">A</span>"),QStringLiteral("<span style=\"background-image:url(https://example.invalid)\">A</span>"),QStringLiteral("<span style=\"color:red\">A"),QStringLiteral("<span data-p-fontsize=\"999px\">A</span>"),QStringLiteral("<span style=\"color:red\" style=\"color:blue\">A</span>"),QStringLiteral("<a href=\"https://example.invalid\">A</a>"),QStringLiteral("<span>A&unknown;</span>")}){
            auto x=rich(QStringLiteral("A"),html);
            check(x.ok()&&x.script.text==QStringLiteral("A")&&x.script.characterRuns.isEmpty()&&x.script.paragraphs.isEmpty()&&x.diagnostic.contains("unsafe"),"unsupported or mismatched HTML atomic fallback");
        }
        QString deepHtml;for(int i=0;i<70;++i)deepHtml+="<span>";deepHtml+="A";for(int i=0;i<70;++i)deepHtml+="</span>";
        check(rich(QStringLiteral("A"),deepHtml).diagnostic.contains("unsafe"),"HTML nesting bound");
        auto terminal=rich(QStringLiteral("A\n\n"),QStringLiteral("<span style=\"color:red\">A<br><br></span>"));
        check(terminal.ok()&&terminal.script.text==QStringLiteral("A\n\n")&&terminal.script.characterRuns.size()==1,"trailing empty lines preserved");

        std::cout<<"LEGACY_TXT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"LEGACY_TXT_FAIL "<<e.what()<<"\n";return 1;}
}
