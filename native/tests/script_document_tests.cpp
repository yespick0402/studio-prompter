#include "script_document.hpp"
#include "document.hpp"
#include "layout.hpp"
#include <QGuiApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QJsonArray>
#include <QLinearGradient>
#include <QElapsedTimer>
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
        Script large;large.text=QString(100000,u'가');large.settings=base.settings;
        QElapsedTimer timer;timer.start();auto largeDoc=stageDocument(large,base);auto largeCap=largeDoc.ok()?captureDocument(*largeDoc.document,{largeDoc.settings},largeDoc.background):CaptureResult{};
        check(largeDoc.ok()&&largeCap.ok()&&largeCap.script.text==large.text,"100k detached document roundtrip");
        std::cout<<"DOCUMENT_TXT_METRICS units=100000 roundtrip_ms="<<timer.elapsed()<<"\n";
        std::cout<<"DOCUMENT_TXT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"DOCUMENT_TXT_FAIL "<<e.what()<<"\n";return 1;}
}
