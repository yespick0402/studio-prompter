#include "script_document.hpp"
#include "document.hpp"
#include "layout.hpp"
#include <QGuiApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QJsonArray>
#include <QLinearGradient>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace prompter;
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static QTextCursor select(QTextDocument &d,int a,int b){QTextCursor c(&d);c.setPosition(a);c.setPosition(b,QTextCursor::KeepAnchor);return c;}
static QTextCharFormat at(QTextDocument &d,int i){return select(d,i,i+1).charFormat();}
static DocumentBaseline baseline(){
    auto s=defaultSettings();auto f=s.value("defaultStyle").toObject();
    f.insert("foreground",QJsonValue(QJsonValue::Null));f.insert("highlight",QJsonValue(QJsonValue::Null));
    f.insert("spacingType","percentage");f.insert("spacing",100);
    s.insert("defaultStyle",f);return {s};
}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    try{
        const auto base=baseline();const QColor bg("#123456");
        QTextDocument live;QFont font=QGuiApplication::font();font.setPixelSize(45);font.setLetterSpacing(QFont::PercentageSpacing,100);live.setDefaultFont(font);
        const auto text=QStringLiteral("\n한글 😀 e\u0301\t\u00a0\u200b\n\n끝\n");
        live.setPlainText(text);
        applyAlignment(live,QTextCursor(&live),Qt::AlignHCenter);
        applyRowFactor(live,QTextCursor(&live),1.5);
        setBlankFactor(live,0);
        const auto emoji=int(text.indexOf(QStringLiteral("😀")));
        QTextCharFormat red;red.setForeground(QColor("#ff3333"));red.setFontWeight(700);red.setFontItalic(true);
        applyCharacter(live,select(live,1,3),red);
        QTextCharFormat hi;hi.setBackground(QColor(0,128,255,100));hi.setFontUnderline(true);hi.setFontStrikeOut(true);
        hi.setFontLetterSpacingType(QFont::AbsoluteSpacing);hi.setFontLetterSpacing(2.5);hi.setProperty(QTextFormat::FontPixelSize,52);
        applyCharacter(live,select(live,emoji,emoji+2),hi);
        QTextCharFormat initial;initial.setForeground(QColor("#20d040"));initial.setProperty(QTextFormat::FontPixelSize,63);
        QTextCursor(live.begin()).setBlockCharFormat(initial);
        QTextCursor(live.findBlockByNumber(2)).setBlockCharFormat(initial);
        QTextCursor(live.lastBlock()).setBlockCharFormat(initial);
        applyRowFactor(live,select(live,live.findBlockByNumber(2).position(),live.findBlockByNumber(2).position()+1),2.5);
        applyAlignment(live,select(live,live.findBlockByNumber(3).position(),live.findBlockByNumber(3).position()+1),Qt::AlignRight);
        const auto raw=live.toRawText();const auto before=live.revision();const bool dirty=live.isModified(),undo=live.isUndoAvailable(),redo=live.isRedoAvailable();
        const auto captured=captureDocument(live,base,bg);
        if(!captured.ok())std::cerr<<"CAPTURE_DIAGNOSTIC "<<captured.diagnostic.toStdString()<<"\n";
        check(captured.ok()&&captured.script.text==text,"capture real Qt raw text exact");
        check(live.toRawText()==raw&&live.revision()==before&&live.isModified()==dirty&&live.isUndoAvailable()==undo&&live.isRedoAvailable()==redo,"capture read only history and dirty unchanged");
        check(captured.script.settings->value("blankFactor").toDouble()==0&&captured.script.settings->value("background")=="#FF123456","actual global blank and canvas background");
        auto enc=encode(captured.script,true);auto dec=decode(enc.bytes);
        check(enc.ok()&&dec.kind==Kind::Native,"actual document to native TXT");
        auto restored=stageDocument(dec.script,base);
        if(!restored.ok())std::cerr<<"STAGE_DIAGNOSTIC "<<restored.diagnostic.toStdString()<<"\n";
        check(restored.ok()&&restored.document.get()!=&live&&restored.document->toRawText()==raw,"detached restore exact raw text");
        auto &d=*restored.document;
        check(!d.isModified()&&!d.isUndoAvailable()&&!d.isRedoAvailable()&&d.isUndoRedoEnabled(),"staged document clean history");
        check(d.defaultFont().pixelSize()==45&&d.defaultFont().families()==live.defaultFont().families()&&blankFactor(d)==0&&restored.background==bg,"default font blank and background");
        check(at(d,1).foreground().color()==QColor("#ff3333")&&at(d,1).fontWeight()==700&&at(d,1).fontItalic(),"selected color weight italic restored");
        check(at(d,emoji).background().color()==QColor(0,128,255,100)&&at(d,emoji).fontUnderline()&&at(d,emoji).fontStrikeOut()&&at(d,emoji).intProperty(QTextFormat::FontPixelSize)==52&&at(d,emoji).fontLetterSpacing()==2.5,"emoji highlight decoration size spacing restored");
        check(d.begin().charFormat().foreground().color()==QColor("#20d040")&&d.findBlockByNumber(2).charFormat().intProperty(QTextFormat::FontPixelSize)==63&&d.lastBlock().charFormat().intProperty(QTextFormat::FontPixelSize)==63,"first empty and terminal initial character formats");
        check(rowFactor(d.findBlockByNumber(2))==2.5&&d.findBlockByNumber(3).blockFormat().alignment()==Qt::AlignRight,"local row and align");
        auto again=captureDocument(d,{restored.settings},restored.background);
        if(!again.ok())std::cerr<<"RECAPTURE_DIAGNOSTIC "<<again.diagnostic.toStdString()<<"\n";
        check(again.ok()&&encode(again.script,true).bytes==enc.bytes,"real document capture restore deterministic supported properties");
        auto plain=decode(QStringLiteral("새 대본\n\n").toUtf8());
        auto plainDoc=stageDocument(plain.script,{*captured.script.settings});
        check(plainDoc.ok()&&plainDoc.document->defaultFont().pixelSize()==45&&blankFactor(*plainDoc.document)==0&&plainDoc.background==bg,"plain imports explicit global baseline");
        check(plainDoc.document->blockCount()==3&&rowFactor(plainDoc.document->begin())==1.5&&plainDoc.document->lastBlock().blockFormat().alignment()==Qt::AlignHCenter&&at(*plainDoc.document,0).foreground().style()==Qt::NoBrush,"plain discards all previous positional styles");
        Script explicitStyles;explicitStyles.text=QStringLiteral("AB\n\n");explicitStyles.settings=defaultSettings();
        auto f=explicitStyles.settings->value("defaultStyle").toObject();f.insert("foreground","#FFFF0000");f.insert("highlight","#FF123456");explicitStyles.settings->insert("defaultStyle",f);
        explicitStyles.characterRuns={{1,1,QJsonObject{{"foreground",QJsonValue(QJsonValue::Null)},{"highlight",QJsonValue(QJsonValue::Null)}}}};
        auto explicitDoc=stageDocument(explicitStyles,base);
        check(explicitDoc.ok()&&at(*explicitDoc.document,0).foreground().color()==QColor("#ff0000")&&at(*explicitDoc.document,0).background().color()==QColor("#123456")&&at(*explicitDoc.document,1).foreground().style()==Qt::NoBrush&&at(*explicitDoc.document,1).background().style()==Qt::NoBrush,"explicit no brush overrides inherited solid colors");
        auto bad=explicitStyles;bad.characterRuns[0].start=100;
        check(!stageDocument(bad,base).ok()&&live.toRawText()==raw&&live.revision()==before,"invalid input cannot mutate live document");
        QTextDocument unsupported;unsupported.setDefaultFont(font);unsupported.setPlainText("x");
        QTextCharFormat gradient;QLinearGradient g(0,0,1,1);g.setColorAt(0,Qt::red);g.setColorAt(1,Qt::blue);gradient.setForeground(QBrush(g));select(unsupported,0,1).mergeCharFormat(gradient);
        check(!captureDocument(unsupported,base,bg).ok(),"unsupported gradient refused rather than silently lost");
        for(auto t:{QString(),QStringLiteral("\n"),QStringLiteral("\n\n"),QStringLiteral(" \t\n ")}){
            Script s;s.text=t;s.settings=base.settings;auto staged=stageDocument(s,base);
            check(staged.ok()&&captureDocument(*staged.document,{staged.settings},staged.background).script.text==t,"empty whitespace and terminal paragraphs");
        }

        const auto plainBytes=exportPlainDocument(live);
        check(plainBytes.ok()&&plainBytes.bytes==text.toUtf8()&&live.toRawText()==raw&&live.revision()==before&&live.isModified()==dirty&&live.isUndoAvailable()==undo&&live.isRedoAvailable()==redo,"plain export exact raw UTF8 and read-only");
        check(exportPlainDocument(unsupported).ok()&&exportPlainDocument(unsupported).bytes=="x","plain export independent of unsupported character style");
        // Compare independent full builds, not cache identity or reused rows.
        auto compareRaster=[&](const QTextDocument &a,const QTextDocument &b){
            const auto x=buildLayout(a,101),y=buildLayout(b,102);
            check(x->rasterComplete&&y->rasterComplete&&x->rows.size()==y->rows.size()&&std::abs(x->end-y->end)<1e-7,"fresh layout total geometry");
            int ink=0;
            for(qsizetype i=0;i<x->rows.size();++i){
                const auto &p=x->rows[i],&q=y->rows[i];
                if(p.offset!=q.offset||p.length!=q.length||p.blank!=q.blank||p.enter!=q.enter||
                    std::abs(p.y-q.y)>1e-7||std::abs(p.height-q.height)>1e-7||std::abs(p.naturalHeight-q.naturalHeight)>1e-7||
                    std::abs(p.enterX-q.enterX)>1e-7||p.rasterHeight!=q.rasterHeight){
                    std::cerr<<"ROW_GEOMETRY_DIFF index="<<i<<" offsets="<<p.offset<<","<<q.offset<<" heights="<<p.height<<","<<q.height<<"\n";
                    throw std::runtime_error("fresh row geometry mismatch");
                }
                const auto pi=p.image(x->width),qi=q.image(y->width);
                if(pi!=qi){std::cerr<<"ROW_PIXEL_DIFF index="<<i<<"\n";throw std::runtime_error("fresh row raster mismatch");}
                if(!pi.isNull())++ink;
            }
            check(ink>0,"fresh row rasters exactly equal and nonempty");
            std::cout<<"DOCUMENT_RENDER_MATCH rows="<<x->rows.size()<<" ink_rows="<<ink<<"\n";
        };
        compareRaster(live,d);
        Script styled;styled.settings=defaultSettings();styled.text=QStringLiteral("첫 줄 ABC 123 😀\n\n두 번째 줄 ");
        styled.text+=QStringLiteral("긴 문장 한글 English 123 ").repeated(8);styled.text+=QStringLiteral("\n마지막\n");
        auto styledFont=styled.settings->value("defaultStyle").toObject();styledFont.insert("foreground","#FF20D040");styledFont.insert("fontSize",45);styledFont.insert("weight",700);styled.settings->insert("defaultStyle",styledFont);
        styled.settings->insert("background","#FF123456");
        styled.characterRuns={{0,2,QJsonObject{{"foreground","#FFFF3333"},{"fontSize",56},{"sizeUnit","px"},{"weight",400},{"italic",true}}},
            {3,3,QJsonObject{{"highlight","#802080FF"},{"underline",true},{"strike",true},{"spacing",3},{"spacingType","absolute"}}},
            {7,3,QJsonObject{{"foreground",QJsonValue(QJsonValue::Null)}}}};
        styled.paragraphs={{0,QJsonObject{{"alignment","right"},{"rowFactor",2.1}}},{1,QJsonObject{{"rowFactor",2.5},{"initialStyle",QJsonObject{{"fontSize",63},{"sizeUnit","px"}}}}}};
        auto sd=stageDocument(styled,base);check(sd.ok(),"mixed long wrapping fixture staged");
        auto canonical=captureDocument(*sd.document,liveBaseline(*sd.document,sd.background),sd.background);
        check(canonical.ok(),"mixed fixture canonical capture");
        auto bytes=encode(canonical.script,true);auto rd=stageDocument(decode(bytes.bytes).script,base);
        check(bytes.ok()&&rd.ok(),"mixed fixture native restoration");
        auto canonical2=captureDocument(*rd.document,liveBaseline(*rd.document,rd.background),rd.background);
        check(canonical2.ok()&&encode(canonical2.script,true).bytes==bytes.bytes,"solid global sparse overrides canonical roundtrip");
        compareRaster(*sd.document,*rd.document);
        check(argc==2,"actual DOM fixtures supplied to document tests");
        QFile fixtures(app.arguments().at(1));check(fixtures.open(QIODevice::ReadOnly),"actual DOM fixture file opened");
        auto fixtureDoc=QJsonDocument::fromJson(fixtures.readAll());
        check(fixtureDoc.isArray()&&fixtureDoc.array().size()==5,"five actual legacy writer fixtures for Qt stage");
        for(auto entry:fixtureDoc.array()){
            auto e=entry.toObject();auto old=importLegacy(e.value("txt").toString().toUtf8());
            auto first=stageDocument(old.script,base);
            check(old.ok()&&first.ok(),"actual legacy writer converted to real Qt document");
            auto cc=captureDocument(*first.document,liveBaseline(*first.document,first.background),first.background);
            auto bb=encode(cc.script,true);auto second=stageDocument(decode(bb.bytes).script,base);
            check(cc.ok()&&bb.ok()&&second.ok()&&cc.script.text==old.script.text,"actual legacy writer native roundtrip through Qt");
            auto rr=captureDocument(*second.document,liveBaseline(*second.document,second.background),second.background);
            check(rr.ok()&&encode(rr.script,true).bytes==bb.bytes,"actual legacy writer canonical recapture");
            compareRaster(*first.document,*second.document);
        }


        // Geometry is explicit and portable, separate from the Qt text and device state.
        const auto schema=OutputSchema::Geometry;
        prompter::output::Geometry geometry;
        geometry.canvasHeight=1707;geometry.marginLeft=1250;geometry.marginRight=2500;
        geometry.marginTop=500;geometry.marginBottom=1000;geometry.leadPosition=3500;
        geometry.leadVisible=false;geometry.leadColor=QStringLiteral("#FF20D040");
        geometry.leadOpacity=55;geometry.leadThicknessHalfPx=7;
        geometry.startMode=QStringLiteral("custom");geometry.startPosition=8000;
        geometry.endMode=QStringLiteral("top");
        check(geometry.valid(),"geometry document fixture valid");
        auto geometryBase=liveBaseline(*sd.document,sd.background,geometry);
        auto gc=captureDocument(*sd.document,geometryBase,sd.background,schema);
        check(gc.ok()&&gc.script.settings->value("output").toObject()==geometry.json()&&gc.script.text==styled.text,"capture explicit output geometry with real mixed document");
        check(!captureDocument(*sd.document,geometryBase,sd.background).ok(),"classic capture refuses geometry rather than dropping it");
        auto gb=encode(gc.script,true,schema);
        auto gd=decode(gb.bytes,false,TextEncoding::Unicode,schema);
        auto gs=stageDocument(gd.script,geometryBase,schema);
        check(gb.ok()&&gd.kind==Kind::Native&&gs.ok()&&gs.geometry&&gs.geometry->json()==geometry.json(),"native v2 detached stage restores all output fields");
        check(!stageDocument(gd.script,base).ok(),"classic staging rejects v2 geometry");
        auto gr=captureDocument(*gs.document,liveBaseline(*gs.document,gs.background,*gs.geometry),gs.background,schema);
        check(gr.ok()&&encode(gr.script,true,schema).bytes==gb.bytes,"v2 document canonical recapture exact");
        compareRaster(*sd.document,*gs.document);
        auto gp=stageDocument(plain.script,geometryBase,schema);
        check(gp.ok()&&gp.geometry&&gp.geometry->json()==geometry.json()&&gp.document->toPlainText()==plain.script.text,"plain staging retains current output geometry");
        auto migrated=decode(bytes.bytes,false,TextEncoding::Unicode,schema);
        auto gm=stageDocument(migrated.script,geometryBase,schema);
        check(gm.ok()&&gm.geometry&&gm.geometry->json()==prompter::output::Geometry{}.json(),"v1 migration uses historical geometry not current settings");
        auto invalidGeometry=geometry;invalidGeometry.canvasHeight=1;
        auto invalidBase=liveBaseline(*sd.document,sd.background,invalidGeometry);
        auto badGeometry=gd.script;badGeometry.settings->insert("output",invalidGeometry.json());
        const auto liveRaw=sd.document->toRawText();const auto liveRevision=sd.document->revision();
        check(!captureDocument(*sd.document,invalidBase,sd.background,schema).ok()&&!stageDocument(badGeometry,geometryBase,schema).ok()&&!stageDocument(plain.script,invalidBase,schema).ok(),"invalid geometry refused on capture and staging");
        check(sd.document->toRawText()==liveRaw&&sd.document->revision()==liveRevision,"invalid geometry cannot mutate real source document");
        check(exportPlainDocument(*gs.document).bytes==styled.text.toUtf8(),"geometry pure export excludes metadata");

        // Preset rebasing: no script replacement, inherited properties follow
        // the new global baseline; meaningful partial overrides survive.
        {
            Script fixture;fixture.text=QStringLiteral("ABCD\n\n한글 😀\n끝");
            fixture.settings=defaultSettings(schema);
            auto original=stageDocument(fixture,{*fixture.settings},schema);
            check(original.ok(),"preset rebase source staged");
            auto &d=*original.document;
            QTextCharFormat global;global.setFontWeight(600);global.setForeground(QColor("#20D040"));
            global.setProperty(QTextFormat::FontPixelSize,50);
            applyCharacter(d,QTextCursor(&d),global);
            QTextCharFormat local;local.setForeground(QColor("#FF3333"));local.setProperty(QTextFormat::FontPixelSize,72);
            applyCharacter(d,select(d,0,2),local);
            applyRowFactor(d,select(d,0,2),2.7);
            applyAlignment(d,select(d,0,2),Qt::AlignRight);
            const auto oldBase=liveBaseline(d,original.background,*original.geometry);
            const auto oldCapture=captureDocument(d,oldBase,original.background,schema);
            const auto oldBytes=encode(oldCapture.script,true,schema).bytes;
            check(oldCapture.ok()&&!oldBytes.isEmpty()&&d.isUndoAvailable(),"preset rebase real prior native history");
            const auto rev=d.revision();const auto raw=d.toRawText();const auto oldDirty=d.isModified();
            auto next=oldBase.settings;
            auto nextStyle=next.value("defaultStyle").toObject();
            nextStyle.insert("foreground","#FF1122CC");nextStyle.insert("fontSize",38);
            nextStyle.insert("weight",400);nextStyle.insert("italic",true);
            next.insert("defaultStyle",nextStyle);next.insert("rowFactor",1.8);next.insert("alignment","left");next.insert("blankFactor",.7);
            auto newGeometry=*original.geometry;newGeometry.canvasHeight=720;next.insert("output",newGeometry.json());
            auto bad=next;bad.insert("unexpected",true);
            check(!stageRebasedSettings(d,oldBase,original.background,bad,schema).ok()&&d.revision()==rev,"invalid preset rejected before mutation");
            auto rebased=stageRebasedSettings(d,oldBase,original.background,next,schema);
            check(rebased.ok()&&rebased.document->toRawText()==raw&&rebased.geometry->json()==newGeometry.json()&&
                d.revision()==rev&&d.isModified()==oldDirty,"preset stages same text without touching source");
            auto &target=*rebased.document;
            check(target.defaultFont().pixelSize()==38&&target.defaultFont().weight()==400&&target.defaultFont().italic()&&
                globalBrushFormat(target).foreground().color()==QColor("#1122CC"),"preset replaces global defaults");
            check(at(target,0).foreground().color()==QColor("#FF3333")&&at(target,0).intProperty(QTextFormat::FontPixelSize)==72&&
                at(target,2).foreground().color()==QColor("#1122CC")&&at(target,2).font().resolve(target.defaultFont()).pixelSize()==38,
                "preset retains distinct local overrides but rebases old global values");
            check(rowFactor(target.begin())==2.7&&target.begin().blockFormat().alignment()==Qt::AlignRight&&
                rowFactor(target.lastBlock())==1.8&&target.lastBlock().blockFormat().alignment()==Qt::AlignLeft&&blankFactor(target)==.7,
                "preset preserves local paragraph overrides and changes global spacing");
            const auto targetCap=captureDocument(target,liveBaseline(target,rebased.background,*rebased.geometry),rebased.background,schema);
            const auto expected=encode(targetCap.script,true,schema).bytes;
            check(targetCap.ok()&&!expected.isEmpty(),"preset staged target canonical");
            QTextDocument different;different.setPlainText(QStringLiteral("different"));
            check(!applyStagedFormatting(d,different)&&d.revision()==rev&&d.toRawText()==raw,"different text cannot enter formatting transaction");
            const auto *identity=&d;QTextCursor held=select(d,0,2);
            check(applyStagedFormatting(d,target)&&&d==identity&&d.toRawText()==raw&&held.anchor()==0&&held.position()==2,
                "preset formatting transaction retains live identity and selection");
            const auto captureBytes=[&](const output::Geometry &g){
                auto cap=captureDocument(d,liveBaseline(d,original.background,g),original.background,schema);
                return cap.ok()?encode(cap.script,true,schema).bytes:QByteArray{};
            };
            check(captureBytes(newGeometry)==expected,"live preset formatting equals staged target");
            d.undo();
            check(captureBytes(*original.geometry)==oldBytes&&d.isUndoAvailable()&&d.isRedoAvailable(),"one native undo restores prior formatting and preserves earlier history");
            d.redo();
            check(captureBytes(newGeometry)==expected&&d.toRawText()==raw,"one native redo restores preset without text edits");
            std::cout<<"PRESET_REBASE_PASS staged=1 local_overrides=1 live_identity=1 undo_redo=1 invalid_guard=1\n";
        }
        Script large;large.text=QString(100000,u'가');large.settings=base.settings;
        QElapsedTimer timer;timer.start();auto largeDoc=stageDocument(large,base);auto largeCap=largeDoc.ok()?captureDocument(*largeDoc.document,{largeDoc.settings},largeDoc.background):CaptureResult{};
        check(largeDoc.ok()&&largeCap.ok()&&largeCap.script.text==large.text,"100k detached document roundtrip");
        std::cout<<"DOCUMENT_TXT_METRICS units=100000 roundtrip_ms="<<timer.elapsed()<<"\n";
        std::cout<<"DOCUMENT_TXT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"DOCUMENT_TXT_FAIL "<<e.what()<<"\n";return 1;}
}
