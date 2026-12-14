#include "script_txt.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <iostream>
#include <stdexcept>
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        check(argc==2,"real DOM fixture path supplied");
        QFile file(app.arguments().at(1));check(file.open(QIODevice::ReadOnly),"actual generated fixture exists");
        QJsonParseError error;auto doc=QJsonDocument::fromJson(file.readAll(),&error);
        check(error.error==QJsonParseError::NoError&&doc.isArray()&&doc.array().size()==5,"five actual browser writer fixtures");
        QJsonObject cases;
        for(auto v:doc.array()){
            auto x=v.toObject();check(x.value("name").isString()&&x.value("txt").isString()&&!cases.contains(x.value("name").toString()),"unique fixture name");
            cases.insert(x.value("name").toString(),x.value("txt"));
        }
        auto load=[&](const char *n){return importLegacy(cases.value(n).toString().toUtf8());};
        auto p=load("plain");
        check(p.ok()&&p.script.text==QStringLiteral("\n한글 English <>& 😀\n\n끝 \t\n")&&p.script.characterRuns.isEmpty(),"actual legacy writer normalization and plain body");
        check(p.script.settings&&p.script.settings->value("defaultStyle").toObject().value("fontSize").toInt()==45,"actual defaultConfig mapped");
        auto n=load("nested");
        check(n.ok()&&n.script.text==QStringLiteral("가😀나다\n끝")&&n.script.characterRuns.size()==3,"actual nested DOM serializer");
        const auto rr=n.script.characterRuns;
        check(rr[0].start==0&&rr[0].length==1&&rr[0].style.value("foreground")=="#FFFF0000"&&rr[0].style.value("fontSize").toInt()==50&&rr[0].style.value("weight").toInt()==400,"actual outer style");
        check(rr[1].start==1&&rr[1].length==2&&rr[1].style.value("spacing").toDouble()==4&&rr[1].style.value("highlight")=="#FFFFFF00","actual nested emoji style");
        check(rr[2].start==3&&rr[2].length==1&&!rr[2].style.contains("highlight"),"actual nested range ends");
        auto para=load("paragraph");
        check(para.ok()&&para.script.text==QStringLiteral("첫\n\n둘")&&para.script.paragraphs.size()==3,"actual DIV P BR text and paragraph count");
        check(para.script.paragraphs[0].style.value("rowFactor").toDouble()==2&&para.script.paragraphs[0].style.value("alignment")=="right","actual full paragraph row/align");
        check(para.script.paragraphs[1].style.value("rowFactor").toDouble()==3&&para.script.paragraphs[2].style.value("alignment")=="left","actual empty and final paragraph");
        auto e=load("entity");
        check(e.ok()&&e.script.text==QStringLiteral("<>&\" \u00a0😀")&&e.script.characterRuns.size()==1&&e.script.characterRuns[0].length==e.script.text.size(),"actual entity escaping");
        auto m=load("mixed");
        check(m.ok()&&m.script.text==QStringLiteral("AB")&&m.script.characterRuns.size()==1&&m.script.paragraphs.isEmpty()&&m.diagnostic.contains("mixed inline line-height"),"actual mixed row not widened");
        for(auto x:{p,n,para,e,m}){
            auto b=encode(x.script,true);auto y=decode(b.bytes);
            check(b.ok()&&y.kind==Kind::Native&&y.script.text==x.script.text&&encode(y.script,true).bytes==b.bytes,"actual writer fixture native deterministic roundtrip");
        }
        std::cout<<"LEGACY_DOM_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"LEGACY_DOM_FAIL "<<e.what()<<"\n";return 1;}
}
