#include "output_geometry.hpp"
#include "script_txt.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <iostream>
#include <stdexcept>
#include <utility>
using namespace prompter::txt;
using prompter::output::Geometry;
static constexpr auto G=OutputSchema::Geometry;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static DecodeResult read(const QByteArray &bytes){return decode(bytes,false,TextEncoding::Unicode,G);}
static DecodeResult legacy(const QByteArray &bytes){return importLegacy(bytes,TextEncoding::Unicode,G);}
static QByteArray legacyFile(const QJsonObject &c){
    return QStringLiteral("한글 ABC\n\n끝\n\n--- [프롬프터 설정값] ---\n").toUtf8()+QJsonDocument(QJsonObject{{"c",c}}).toJson(QJsonDocument::Compact);
}
static QJsonObject root(const QByteArray &bytes){
    const auto start=bytes.lastIndexOf(header().toUtf8())+header().toUtf8().size();
    const auto end=bytes.lastIndexOf(footer().toUtf8());
    return QJsonDocument::fromJson(bytes.mid(start,end-start)).object();
}
static QByteArray envelope(const QString &body,const QJsonObject &meta){return body.toUtf8()+header().toUtf8()+QJsonDocument(meta).toJson(QJsonDocument::Compact)+footer().toUtf8()+"\n";}
static QJsonObject outputOf(const DecodeResult &r){return r.script.settings?r.script.settings->value("output").toObject():QJsonObject{};}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        const Geometry defaults;
        const QRectF macCanvas((592.0-960.0*298.0/540.0)/2.0,0,960.0*298.0/540.0,298);
        const auto macLead=prompter::output::deviceAlignedLead(macCanvas,540,270,1.5,1,false);
        check(macLead==QRectF(32,149,528,1),"fractional Mac preview lead occupies exactly one physical row");
        const QRectF full(0,0,960,540);
        check(prompter::output::deviceAlignedLead(full,540,270,1.5,1,false)==QRectF(0,270,960,2),"default output lead whole physical pixels");
        check(prompter::output::deviceAlignedLead(full,540,270,1.5,2,false)==QRectF(0,270,960,1.5),"Retina preserves exact half-unit thickness");
        const QRectF custom(0,0,800,600);
        const auto normal=prompter::output::deviceAlignedLead(custom,720,252,20,1,false);
        const auto mirrored=prompter::output::deviceAlignedLead(custom,720,252,20,1,true);
        check(normal.height()==mirrored.height()&&normal.top()+mirrored.bottom()==600&&normal.center().y()==210,"mirrored lead stays centered on reflected reference coordinate");
        const auto top=prompter::output::deviceAlignedLead(full,540,0,1,1,false);
        const auto bottom=prompter::output::deviceAlignedLead(full,540,540,1,1,false);
        check(top==QRectF(0,0,960,1)&&bottom==QRectF(0,539,960,1),"edge lead stays visible inside canvas");
        check(prompter::output::deviceAlignedLead(full,540,270,1.5,0,false).isEmpty()&&
              prompter::output::deviceAlignedLead(QRectF(),540,270,1.5,1,false).isEmpty(),"invalid device geometry rejected");
        check(defaults.valid()&&defaults.canvasHeight==540&&Geometry::marginPixels(960,defaults.marginLeft)==60&&Geometry::marginPixels(960,defaults.marginRight)==60,"native defaults match historical canvas margins");
        check(defaults.leadPosition==5000&&defaults.leadColor=="#FFD94841"&&defaults.leadThicknessHalfPx==3&&defaults.leadVisible&&defaults.leadOpacity==100&&defaults.startMode=="lead"&&defaults.endMode=="lead","historical lead and start end defaults");
        check(Geometry::fromJson(defaults.json()).has_value()&&Geometry::fromJson(defaults.json())->json()==defaults.json(),"geometry value roundtrip");
        check(Geometry::heightForRatio(16,9)==540&&Geometry::heightForRatio(16,10)==600&&Geometry::heightForRatio(4,3)==720&&Geometry::heightForRatio(5,4)==768,"standard reference ratios");
        check(Geometry::heightForRatio(21,9)==411&&Geometry::heightForRatio(9,16)==1707&&Geometry::heightForRatio(2560,1080)==405,"wide portrait and legacy ultrawide ratio");
        check(Geometry::heightForRatio(16,3)==180&&Geometry::heightForRatio(4,9)==2160,"inclusive ratio limits");
        check(!Geometry::heightForRatio(0,9)&&!Geometry::heightForRatio(16,0)&&!Geometry::heightForRatio(8193,1080)&&!Geometry::heightForRatio(100,1)&&!Geometry::heightForRatio(1,100),"unsafe ratios rejected");
        check(Geometry::marginPixels(960,4000)==384&&Geometry::marginPixels(180,4000)==72&&Geometry::marginPixels(180,250)==5&&Geometry::marginPixels(960,-1)==-1,"integer half-up margin conversion");
        auto g=defaults;g.canvasHeight=1707;g.marginLeft=4000;g.marginRight=0;g.marginTop=1000;g.marginBottom=4000;g.leadPosition=0;g.leadVisible=false;g.leadColor="#FF00AA22";g.leadOpacity=0;g.leadThicknessHalfPx=50;g.startMode="custom";g.startPosition=12000;g.endMode="top";
        check(g.valid()&&Geometry::fromJson(g.json())->json()==g.json(),"nondefault geometry exact");
        Script v1;v1.text=QStringLiteral("가😀나\n\n끝");v1.settings=defaultSettings();v1.characterRuns.append({1,2,QJsonObject{{"foreground","#FFFF0000"}}});v1.paragraphs.append({1,QJsonObject{{"rowFactor",2.0}}});
        const auto old=encode(v1,true);
        check(old.ok()&&root(old.bytes).value("version")==1&&decode(old.bytes).script.settings==v1.settings,"classic codec remains v1");
        auto upgraded=read(old.bytes);
        check(upgraded.kind==Kind::Native&&upgraded.script.text==v1.text&&outputOf(upgraded)==defaults.json()&&upgraded.script.characterRuns.size()==1&&upgraded.script.characterRuns[0].start==1&&upgraded.script.characterRuns[0].length==2&&upgraded.script.paragraphs.size()==1,"v1 opt-in migration keeps text ranges and historical output defaults");
        auto base=*upgraded.script.settings;base.remove("output");check(base==*v1.settings,"v1 global styles untouched");
        auto s=upgraded.script;s.settings->insert("output",g.json());
        auto enc=encode(s,true,G);
        check(enc.ok()&&root(enc.bytes).value("version")==2,"v2 explicit writer");
        auto d=read(enc.bytes);
        check(d.kind==Kind::Native&&d.script.settings==s.settings&&d.script.text==s.text&&d.script.characterRuns[0].style==s.characterRuns[0].style&&d.script.paragraphs[0].style==s.paragraphs[0].style&&encode(d.script,true,G).bytes==enc.bytes,"v2 exact deterministic roundtrip");
        check(!decode(enc.bytes).ok()&&!encode(s,true).ok()&&!encode(v1,true,G).ok(),"classic controller rejects unhandled output schema and explicit v2 requires output");
        check(encode(s,false,G).bytes==s.text.toUtf8()&&encode(s,false).bytes==s.text.toUtf8(),"pure text independent of output");
        auto plain=read(s.text.toUtf8());check(plain.kind==Kind::Plain&&!plain.script.settings,"plain text retains caller-owned settings");
        auto edited=read(QByteArray("changed\n")+enc.bytes);
        check(edited.kind==Kind::EditedBody&&edited.script.characterRuns.isEmpty()&&edited.script.paragraphs.isEmpty()&&edited.script.settings==s.settings,"edited body retains validated v2 globals only");
        auto malformed=[&](const QJsonObject &bad){
            auto x=s;x.settings->insert("output",bad);
            auto meta=root(enc.bytes);meta.insert("settings",*x.settings);
            return !Geometry::fromJson(bad)&&!encode(x,true,G).ok()&&!read(envelope(x.text,meta)).ok();
        };
        for(const auto &p:std::initializer_list<std::pair<const char*,QJsonValue>>{{"canvasHeight",179},{"canvasHeight",2161},{"canvasHeight",540.5},{"marginLeft",4001},{"marginRight",-1},{"marginTop","0"},{"marginBottom",4001},{"leadPosition",10001},{"leadVisible",1},{"leadColor","#00FFFFFF"},{"leadColor","#FFZZFFFF"},{"leadOpacity",101},{"leadThicknessHalfPx",0},{"leadThicknessHalfPx",51},{"startMode","auto"},{"startPosition",12001},{"endMode","bottom"},{"leadOpacity",50.5}}){
            auto bad=g.json();bad.insert(p.first,p.second);check(malformed(bad),"malformed output field rejected by model encoder and decoder");
        }
        auto bad=g.json();bad.remove("leadColor");check(malformed(bad),"missing output key rejected");
        bad=g.json();bad.remove("leadColor");bad.insert("monitorId","secret");check(malformed(bad),"unknown device key rejected");
        bad=g.json();bad.insert("monitorId","secret");check(malformed(bad),"extra output key rejected");
        auto m=root(enc.bytes);m.insert("version",1);check(!read(envelope(s.text,m)).ok(),"v1 cannot smuggle output");
        m=root(old.bytes);m.insert("version",2);check(!read(envelope(v1.text,m)).ok(),"v2 requires complete output");
        m=root(enc.bytes);m.insert("version",3);check(!read(envelope(s.text,m)).ok(),"future version rejected");
        auto duplicate=enc.bytes;duplicate.replace("\"leadOpacity\": 0","\"leadOpacity\": 0, \"leadOpacity\": 0");check(duplicate!=enc.bytes&&!read(duplicate).ok(),"nested duplicate output key rejected");
        auto escaped=enc.bytes;escaped.replace("\"leadOpacity\": 0","\"leadOpacity\": 0, \"\\u006ceadOpacity\": 0");check(escaped!=enc.bytes&&!read(escaped).ok(),"escaped nested duplicate rejected");
        auto l=legacy(legacyFile(QJsonObject{}));auto lg=Geometry::fromJson(outputOf(l));
        check(l.kind==Kind::LegacyConverted&&lg&&lg->canvasHeight==540&&lg->marginLeft==781&&lg->marginRight==781&&lg->marginTop==0&&lg->marginBottom==0,"legacy actual default ratio and fractional margins");
        check(lg->leadColor=="#FFFF2222"&&lg->leadOpacity==85&&lg->leadThicknessHalfPx==4&&lg->startMode=="custom"&&lg->startPosition==5000&&lg->endMode=="lead","legacy default lead and custom start converted");
        check(l.diagnostic.contains("padBottom")&&l.diagnostic.contains("not a fixed clipping margin"),"legacy bottom padding semantic warning");
        QJsonObject config{{"canvasWidth",1440},{"canvasHeight",1080},{"padLeft",144},{"padRight",288},{"padTop",20},{"padBottom",0},{"leadPos","35.25"},{"leadEnabled",false},{"leadColor","#abc"},{"leadOpacity",75},{"leadThickness",6},{"startOffsetPct",110},{"endMode","topScreen"},{"selectedScreenIdx",2}};
        const auto legacyBytes=legacyFile(config);
        l=legacy(legacyBytes);lg=Geometry::fromJson(outputOf(l));
        check(l.ok()&&lg&&lg->canvasHeight==720&&lg->marginLeft==1000&&lg->marginRight==2000&&lg->marginTop==0&&lg->marginBottom==0,"legacy custom aspect and asymmetric margins");
        check(lg->leadPosition==3525&&!lg->leadVisible&&lg->leadColor=="#FFAABBCC"&&lg->leadOpacity==75&&lg->leadThicknessHalfPx==8&&lg->startPosition==11000&&lg->endMode=="top","legacy nondefault line and bounds");
        check(l.diagnostic.contains("padTop")&&l.diagnostic.contains("selectedScreenIdx")&&!l.script.settings->contains("selectedScreenIdx"),"legacy padding and device warnings");
        check(!importLegacy(legacyBytes).script.settings->contains("output")&&importLegacy(legacyBytes).diagnostic.contains("geometry not imported"),"existing live import remains classic");
        config.insert("canvasWidth",0);config.insert("leadEnabled","false");config.insert("leadColor","url(file:///x)");config.insert("startOffsetPct",121);config.insert("endMode","invalid");
        l=legacy(legacyFile(config));lg=Geometry::fromJson(outputOf(l));
        check(l.ok()&&lg&&lg->canvasHeight==540&&lg->marginLeft==625&&lg->leadVisible&&lg->leadColor==defaults.leadColor&&lg->startMode=="lead"&&lg->endMode=="lead"&&l.diagnostic.contains("canvasWidth")&&l.diagnostic.contains("leadColor")&&l.diagnostic.contains("startOffsetPct")&&l.diagnostic.contains("endMode"),"legacy invalid fields warned and safe defaults");
        // Regression: the HTML candidate must validate in the caller's
        // schema, rather than rejecting valid v2 globals with the v1 writer.
        const auto styled=QStringLiteral("가😀나");
        const auto rich=styled.toUtf8()+QStringLiteral("\n\n--- [프롬프터 설정값] ---\n").toUtf8()+
            QJsonDocument(QJsonObject{{"c",QJsonObject{{"leadPos",35}}},{"h",QStringLiteral("가<span style=\"color:#ff0000\">😀</span>나")},{"p",styled}}).toJson(QJsonDocument::Compact);
        const auto oldRich=importLegacy(rich),newRich=legacy(rich);
        check(oldRich.ok()&&newRich.ok()&&newRich.script.text==styled&&newRich.script.characterRuns.size()==1&&oldRich.script.characterRuns.size()==1,"v2 legacy rich candidate accepted with correct schema");
        check(newRich.script.characterRuns[0].start==1&&newRich.script.characterRuns[0].length==2&&newRich.script.characterRuns[0].style==oldRich.script.characterRuns[0].style&&outputOf(newRich).value("leadPosition")==3500,"v2 legacy rich Unicode ranges and geometry preserved together");
        check(encode(newRich.script,true,G).ok()&&!newRich.diagnostic.contains("HTML unsupported, unsafe or text mismatch"),"valid rich candidate not discarded");
        const auto unsafe=styled.toUtf8()+QStringLiteral("\n\n--- [프롬프터 설정값] ---\n").toUtf8()+
            QJsonDocument(QJsonObject{{"c",QJsonObject{{"leadPos",35}}},{"h",QStringLiteral("<script>bad</script>")},{"p",styled}}).toJson(QJsonDocument::Compact);
        const auto rejected=legacy(unsafe);
        check(rejected.ok()&&rejected.script.text==styled&&rejected.script.characterRuns.isEmpty()&&rejected.script.paragraphs.isEmpty()&&rejected.diagnostic.contains("unsafe")&&outputOf(rejected).value("leadPosition")==3500,"v2 unsafe HTML remains atomic fallback with valid geometry");
        check(argc==2,"real DOM fixtures path");
        QFile f(app.arguments().at(1));check(f.open(QIODevice::ReadOnly),"real DOM fixtures accessible");
        auto fixtures=QJsonDocument::fromJson(f.readAll());check(fixtures.isArray()&&fixtures.array().size()==5,"five actual browser writer fixtures");
        for(const auto &v:fixtures.array()){
            const auto bytes=v.toObject().value("txt").toString().toUtf8();
            const auto classic=importLegacy(bytes),modern=legacy(bytes);
            std::cout<<"DOM_FIXTURE "<<v.toObject().value("name").toString().toStdString()<<" classic_runs="<<classic.script.characterRuns.size()<<" geometry_runs="<<modern.script.characterRuns.size()<<" classic_paragraphs="<<classic.script.paragraphs.size()<<" geometry_paragraphs="<<modern.script.paragraphs.size()<<"\n";
            check(classic.ok()&&modern.ok()&&modern.script.text==classic.script.text&&modern.script.characterRuns.size()==classic.script.characterRuns.size()&&modern.script.paragraphs.size()==classic.script.paragraphs.size(),"real writer geometry import retains body and style count");
            auto global=*modern.script.settings;global.remove("output");
            bool exact=global==*classic.script.settings;
            for(qsizetype i=0;i<modern.script.characterRuns.size();++i){const auto &a=modern.script.characterRuns[i],&b=classic.script.characterRuns[i];exact&=a.start==b.start&&a.length==b.length&&a.style==b.style;}
            for(qsizetype i=0;i<modern.script.paragraphs.size();++i){const auto &a=modern.script.paragraphs[i],&b=classic.script.paragraphs[i];exact&=a.index==b.index&&a.style==b.style;}
            check(exact&&Geometry::fromJson(outputOf(modern)).has_value(),"real writer all previous portable styles unchanged");
            auto e=encode(modern.script,true,G);check(e.ok()&&encode(read(e.bytes).script,true,G).bytes==e.bytes,"real writer v2 deterministic roundtrip");
        }
        std::cout<<"OUTPUT_GEOMETRY_CODEC_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"OUTPUT_GEOMETRY_CODEC_FAIL "<<e.what()<<"\n";return 1;}
}
