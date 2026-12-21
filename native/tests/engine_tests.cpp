#include "document.hpp"
#include "layout.hpp"
#include "playback.hpp"
#include "tick_timing.hpp"
#include "frame_meter.hpp"
#include "async_layout.hpp"
#include <QThread>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QTextBlock>
#include <QFont>
#include <QColor>
#include <iostream>
#include <cmath>
#include <stdexcept>
#include <thread>
#include <algorithm>
using namespace prompter;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);std::cout<<"PASS "<<what<<"\n";}
static QTextCursor select(QTextDocument &d,int a,int b){QTextCursor c(&d);c.setPosition(a);c.setPosition(b,QTextCursor::KeepAnchor);return c;}
static QTextCharFormat charAt(QTextDocument &d,int i){return select(d,i,i+1).charFormat();}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    try{
        {
            using namespace std::chrono;
            const auto t=FrameMeter::Time{}+seconds(10);
            FrameMeter p,o;p.setContext(true,true,60);o.setContext(true,true,120);
            p.arm(10,4,t);o.arm(10,4,t);
            p.mark(t+milliseconds(1));p.scene(9,t+milliseconds(2));p.mark(t+milliseconds(3));
            check(p.timing(10).scene<0&&p.timing(10).callback<0,"frame timing rejects stale scene and callback without matching scene");
            p.scene(10,t+milliseconds(5));o.scene(10,t+milliseconds(6));
            check(p.timing(10).scene==9&&p.timing(10).callback<0,"scene completion distinct from frame callback");
            p.mark(t+milliseconds(8));o.mark(t+milliseconds(12));
            check(p.timing(10).callback==12&&o.timing(10).scene==10&&o.timing(10).callback==16,"independent window timestamps");
            p.scene(10,t+milliseconds(15));p.mark(t+milliseconds(20));p.reset();
            check(p.timing(10).scene==9&&p.timing(10).callback==12,"first timing stable and independent cadence reset");
            p.arm(11,7,t+milliseconds(21));p.scene(10,t+milliseconds(22));p.mark(t+milliseconds(23));
            check(p.timing(10).callback<0&&p.timing(11).callback<0,"superseding revision cannot receive older callback");
            p.setContext(false,false,0);p.scene(11,t+milliseconds(24));p.mark(t+milliseconds(25));p.setContext(true,true,60);
            check(p.timing(11).scene<0&&p.timing(11).callback<0,"hide and reopen never backfill pending timing");
            p.arm(12,2,t+milliseconds(26));p.scene(12,t+milliseconds(27));p.invalidateScene();p.mark(t+milliseconds(28));
            check(p.timing(12).callback<0,"invalidated scene cannot certify presentation");
            p.reset();o.reset();p.mark(t+milliseconds(30));p.mark(t+milliseconds(46));
            o.mark(t+milliseconds(30));o.mark(t+milliseconds(46));
            check(p.read(t+milliseconds(46)).late==0&&o.read(t+milliseconds(46)).late==1,"16ms interval classified against actual 60 and 120Hz");
            p.setContext(true,true,0);
            check(p.read(t+milliseconds(46)).samples==0,"refresh change clears previous interval population");
            p.mark(t+milliseconds(50));p.mark(t+milliseconds(70));
            check(!p.read(t+milliseconds(70)).refreshKnown&&p.read(t+milliseconds(70)).samples==1,"unknown refresh still measures cadence without invented late threshold");
            p.setContext(true,true,60);p.mark(t+milliseconds(80));p.mark(t+milliseconds(90));
            check(p.read(t+milliseconds(1200)).samples==0,"no recent callback does not report stale FPS");
            p.mark(t+milliseconds(1300));
            check(p.read(t+milliseconds(1300)).max==1210&&p.read(t+milliseconds(1300)).late==1,"continuous callback gap over one second retained");
            p.setContext(true,false,60);p.mark(t+milliseconds(2500));
            check(p.read(t+milliseconds(2500)).samples==0,"idle callback gap resets cadence");
            p.setContext(true,true,60);
            for(int i=0;i<260;++i)p.mark(t+milliseconds(3000+i*10));
            check(p.read(t+milliseconds(5590)).samples==240&&p.read(t+milliseconds(5590)).fps==100,"rolling cadence bounded to 240 intervals");
            std::cout<<"FRAME_METER_PASS\n";
        }
        check(chooseRasterPolicy(4305,0).lanes==1&&chooseRasterPolicy(4305,1).lanes==1&&chooseRasterPolicy(4305,2).lanes==1,"unknown and low-core CPU policy reserves GUI capacity");
        check(chooseRasterPolicy(4305,3).lanes==2&&chooseRasterPolicy(4305,4).lanes==3&&chooseRasterPolicy(4305,5).lanes==3&&chooseRasterPolicy(4305,6).lanes==4&&chooseRasterPolicy(4305,8).lanes==4&&chooseRasterPolicy(4305,128).lanes==4,"adaptive CPU lane ceiling with low-core GUI reservation");
        check(chooseRasterPolicy(4305,3).batchBlocks==32&&chooseRasterPolicy(4305,4).batchBlocks==21&&chooseRasterPolicy(4305,6).batchBlocks==16,"maximize bounded wave without exceeding 64 paragraphs");
        bool reserveOk=true;
        for(unsigned cpu=2;cpu<=128;++cpu){const auto p=chooseRasterPolicy(4305,cpu);reserveOk=reserveOk&&unsigned(p.lanes)<cpu&&(cpu<5||unsigned(p.lanes)<=cpu-2);}
        check(reserveOk,"at least one low-core and two higher-core logical CPUs reserved");
        check(chooseRasterPolicy(255,64).lanes==1&&chooseRasterPolicy(512,64).lanes==2&&chooseRasterPolicy(4305,64,2).lanes==2,"small work and explicit comparison cap limit lanes");
        bool waveBound=true;
        for(unsigned cpu=0;cpu<=64;++cpu){auto p=chooseRasterPolicy(4305,cpu);waveBound=waveBound&&p.lanes*p.batchBlocks<=64&&p.lanes>=1&&p.lanes<=4;}
        check(waveBound,"adaptive batch waves never exceed 64 paragraphs");
        QTextDocument searchDoc;searchDoc.setPlainText(QStringLiteral("가나다 ABC\nABC\n끝😀"));
        check(decodeSearchField(QStringLiteral("ABC\\nABC"))==QStringLiteral("ABC\nABC")&&decodeSearchField(QStringLiteral("\\\\n"))==QStringLiteral("\\n"),"literal search escape syntax");
        const auto match=findLiteralMatches(searchDoc,QStringLiteral("abc\nABC"));
        check(match.size()==1&&match.front().start==4&&match.front().length==7,"literal newline search preserves UTF-16 positions");
        check(findLiteralMatches(searchDoc,QStringLiteral("abc"),Qt::CaseSensitive).isEmpty()&&findLiteralMatches(searchDoc,QStringLiteral("abc")).size()==2,"literal case sensitivity");
        check(findLiteralMatches(searchDoc,QStringLiteral("😀")).size()==1&&findLiteralMatches(searchDoc,QStringLiteral("😀")).front().length==2,"literal surrogate pair search");
        QTextCharFormat red;red.setForeground(QColor(Qt::red));applyCharacter(searchDoc,select(searchDoc,4,5),red);
        QTextCharFormat blue;blue.setForeground(QColor(Qt::blue));applyCharacter(searchDoc,select(searchDoc,8,9),blue);
        searchDoc.clearUndoRedoStacks();const auto searchOriginal=searchDoc.toPlainText();
        check(replaceLiteralMatches(searchDoc,QStringLiteral("ABC"),QStringLiteral("한"))==2&&searchDoc.toPlainText()==QStringLiteral("가나다 한\n한\n끝😀"),"replace literal all");
        check(charAt(searchDoc,4).foreground().color()==QColor(Qt::red)&&charAt(searchDoc,6).foreground().color()==QColor(Qt::blue),"replacement inherits first match character format");
        searchDoc.undo();check(searchDoc.toPlainText()==searchOriginal&&!searchDoc.isUndoAvailable()&&charAt(searchDoc,4).foreground().color()==QColor(Qt::red),"replace all one undo including formatting");
        searchDoc.redo();check(searchDoc.toPlainText()==QStringLiteral("가나다 한\n한\n끝😀"),"replace all redo");
        check(replaceLiteralMatches(searchDoc,QStringLiteral("한"),QStringLiteral("X"),Qt::CaseSensitive,5)==0,"reject stale replace-one offset");
        check(replaceLiteralMatches(searchDoc,QStringLiteral("한\n한"),QStringLiteral("새\n줄"),Qt::CaseSensitive)==1&&searchDoc.toPlainText()==QStringLiteral("가나다 새\n줄\n끝😀"),"replace across newline");
        QTextDocument bridged;bridged.setPlainText(QStringLiteral("여러\n분 여러분 여러 분 여\n러\n분 여러\n\n분"));
        const auto bridgedOriginal=bridged.toPlainText();const auto bridges=findLiteralMatches(bridged,QStringLiteral("여러분"));
        check(bridges.size()==4&&bridges[0].start==0&&bridges[0].length==4&&bridges[1].start==5&&bridges[1].length==3&&bridges[2].length==5&&bridges[3].length==5,"ignore paragraph breaks maps original spans, preserves spaces");
        check(findLiteralMatches(bridged,QStringLiteral("여러분"),Qt::CaseInsensitive,false).size()==1,"exact search option ignores no breaks");
        check(findLiteralMatches(bridged,QStringLiteral("여러\n분")).size()==1&&findLiteralMatches(bridged,QStringLiteral("\n\n")).size()==1,"explicit newline search remains exact");
        bridged.clearUndoRedoStacks();
        check(replaceLiteralMatches(bridged,QStringLiteral("여러분"),QStringLiteral("참석자"))==-2&&bridged.toPlainText()==bridgedOriginal&&!bridged.isUndoAvailable(),"implicit mixed batch protects original paragraphs atomically");
        check(replaceLiteralMatches(bridged,QStringLiteral("여러분"),QStringLiteral("참석자"),Qt::CaseInsensitive,0)==-2&&bridged.toPlainText()==bridgedOriginal,"implicit single replacement protects original paragraph");
        check(replaceLiteralMatches(bridged,QStringLiteral("여러분"),QStringLiteral("참석자"),Qt::CaseInsensitive,5)==1,"ordinary match still individually replaceable");
        bridged.undo();check(bridged.toPlainText()==bridgedOriginal,"ordinary replace undo with bridging enabled");
        check(replaceLiteralMatches(bridged,QStringLiteral("여러\n분"),QStringLiteral("참석자"))==1&&bridged.toPlainText().startsWith(QStringLiteral("참석자 여러분")),"explicit cross-line replacement remains supported");
        bridged.undo();check(bridged.toPlainText()==bridgedOriginal,"explicit cross-line replace undo");
        QTextDocument soft;soft.setPlainText(QStringLiteral("AB")+QChar(QChar::LineSeparator)+QStringLiteral("cd😀"));
        const auto softMatches=findLiteralMatches(soft,QStringLiteral("abcd😀"));
        check(softMatches.size()==1&&softMatches[0].start==0&&softMatches[0].length==7&&findLiteralMatches(soft,QStringLiteral("abcd😀"),Qt::CaseSensitive).isEmpty(),"soft line break and surrogate offset mapping");
        QTextDocument onlyBreaks;onlyBreaks.setPlainText(QStringLiteral("\n\n"));
        check(findLiteralMatches(onlyBreaks,QStringLiteral("여러분")).isEmpty(),"all newline input safely produces no bridged match");
        QTextDocument repetitive;repetitive.setPlainText(QString(10001,QLatin1Char('a')));
        check(replaceLiteralMatches(repetitive,QStringLiteral("a"),QStringLiteral("b"))==-1&&repetitive.toPlainText()==QString(10001,QLatin1Char('a')),"replace safety limit is all or nothing");
        QTextDocument expansion;expansion.setPlainText(QStringLiteral("aa"));
        check(replaceLiteralMatches(expansion,QStringLiteral("a"),QString(500001,QLatin1Char('b')))==-1&&expansion.toPlainText()==QStringLiteral("aa"),"replace rejects oversized result");
        QTextDocument history;QFont historyFont;historyFont.setPixelSize(40);history.setDefaultFont(historyFont);
        history.setPlainText(QStringLiteral("AB\n\nCD"));
        history.clearUndoRedoStacks();history.setModified(false);
        const auto historyOriginal=captureLayout(history);
        const auto firstOriginal=history.begin().charFormat();
        QTextCharFormat newGlobal;newGlobal.setProperty(QTextFormat::FontPixelSize,60);newGlobal.setFontWeight(QFont::Bold);
        applyCharacter(history,QTextCursor(&history),newGlobal);
        const auto historyStyled=captureLayout(history);
        const auto firstStyled=history.begin().charFormat();
        check(history.defaultFont().pixelSize()==60&&historyStyled.blocks[1].emptyFont.pixelSize()==60,"whole format history records font default and empty paragraph");
        history.undo();
        auto sameInput=[](const LayoutInput &a,const LayoutInput &b){
            if(a.font!=b.font||a.blocks.size()!=b.blocks.size())return false;
            for(qsizetype i=0;i<a.blocks.size();++i)if(!a.blocks[i].sameContent(b.blocks[i])||a.blocks[i].offset!=b.blocks[i].offset)return false;
            return true;
        };
        const auto undone=captureLayout(history);
        std::cout<<"UNDO_DEFAULTS font_equal="<<(undone.font==historyOriginal.font)<<" first_format_equal="<<(history.begin().charFormat()==firstOriginal)<<" undo_steps="<<history.availableUndoSteps()<<" redo_steps="<<history.availableRedoSteps()<<"\n";
        for(qsizetype i=0;i<undone.blocks.size()&&i<historyOriginal.blocks.size();++i){
            const auto &a=undone.blocks[i],&b=historyOriginal.blocks[i];
            std::cout<<"UNDO_BLOCK "<<i<<" exact="<<a.sameContent(b)<<" font_equal="<<(a.emptyFont==b.emptyFont)<<" size="<<a.emptyFont.pixelSize()<<"/"<<b.emptyFont.pixelSize()<<" formats="<<a.formats.size()<<"/"<<b.formats.size()<<"\n";
        }
        check(history.begin().charFormat()==firstOriginal,"one undo restores initial paragraph character format");
        check(sameInput(undone,historyOriginal)&&!history.isUndoAvailable(),"one undo restores original font and paragraph formats");
        history.redo();check(sameInput(captureLayout(history),historyStyled)&&history.begin().charFormat()==firstStyled,"one redo restores all global formatting");
        check(setBlankFactor(history,.8)&&blankFactor(history)==.8,"global blank history apply");
        history.undo();check(blankFactor(history)==DefaultBlankFactor&&sameInput(captureLayout(history),historyStyled),"blank undo restores default property without reverting font");
        history.redo();check(blankFactor(history)==.8,"blank redo restores property");
        history.undo();QTextCursor historyEdit(&history);historyEdit.movePosition(QTextCursor::End);historyEdit.insertText(QStringLiteral("X"));
        check(!history.isRedoAvailable()&&blankFactor(history)==DefaultBlankFactor,"text edit discards settings redo branch");
        history.undo();history.undo();
        check(sameInput(captureLayout(history),historyOriginal)&&history.toPlainText()==QStringLiteral("AB\n\nCD"),"interleaved undo restores original document");
        // First paragraph has a special Qt format slot even for a completely
        // empty document; color-only changes may leave defaultFont unchanged.
        QTextDocument emptyHistory;emptyHistory.setDefaultFont(historyFont);
        emptyHistory.clearUndoRedoStacks();emptyHistory.setModified(false);
        const auto emptyOriginal=captureLayout(emptyHistory);
        const auto emptyFirst=emptyHistory.begin().charFormat();
        QTextCharFormat foregroundOnly;foregroundOnly.setForeground(QColor(Qt::red));
        applyCharacter(emptyHistory,QTextCursor(&emptyHistory),foregroundOnly);
        check(emptyHistory.begin().charFormat().foreground().color()==QColor(Qt::red)&&emptyHistory.isUndoAvailable(),"empty document foreground history records initial format");
        emptyHistory.undo();
        check(emptyHistory.begin().charFormat()==emptyFirst&&sameInput(captureLayout(emptyHistory),emptyOriginal)&&!emptyHistory.isUndoAvailable(),"empty document first format undo restores exact baseline");
        emptyHistory.redo();
        check(emptyHistory.begin().charFormat().foreground().color()==QColor(Qt::red),"empty document first format redo");
        QTextDocument firstMixed;firstMixed.setDefaultFont(historyFont);firstMixed.setPlainText(QStringLiteral("AB\nCD"));
        QTextCharFormat firstPatch;firstPatch.setForeground(QColor(Qt::blue));
        QTextCursor(firstMixed.begin()).mergeBlockCharFormat(firstPatch);
        firstMixed.clearUndoRedoStacks();firstMixed.setModified(false);
        const auto mixedOriginal=captureLayout(firstMixed);const auto mixedFirst=firstMixed.begin().charFormat();
        applyCharacter(firstMixed,QTextCursor(&firstMixed),foregroundOnly);
        const auto mixedStyled=captureLayout(firstMixed);
        firstMixed.undo();check(firstMixed.begin().charFormat()==mixedFirst&&sameInput(captureLayout(firstMixed),mixedOriginal)&&!firstMixed.isUndoAvailable(),"global color undo preserves prior distinct initial paragraph format");
        firstMixed.redo();check(sameInput(captureLayout(firstMixed),mixedStyled)&&firstMixed.begin().charFormat().foreground().color()==QColor(Qt::red),"global color redo restores initial and ordinary fragments");
        QTextDocument blankHistory;blankHistory.setPlainText(QStringLiteral("A\n\nB"));
        blankHistory.clearUndoRedoStacks();blankHistory.setModified(false);int blankSignals=0;
        QObject::connect(&blankHistory,&QTextDocument::contentsChanged,&blankHistory,[&]{++blankSignals;});
        setBlankFactor(blankHistory,.7);
        check(blankHistory.isUndoAvailable()&&blankSignals>0,"blank-only command notifies native document change");
        const int afterApply=blankSignals;blankHistory.undo();
        check(blankFactor(blankHistory)==DefaultBlankFactor&&blankSignals>afterApply&&!blankHistory.isUndoAvailable(),"blank-only undo notifies document change");
        blankHistory.redo();blankHistory.setPlainText(QStringLiteral("new"));
        check(blankFactor(blankHistory)==.7&&!blankHistory.isUndoAvailable()&&!blankHistory.isRedoAvailable(),"new text baseline preserves global blank setting and clears history");
        QTextDocument pasteDoc;pasteDoc.setPlainText(QStringLiteral("앞뒤"));
        QFont pasteFont;pasteFont.setPixelSize(45);pasteDoc.setDefaultFont(pasteFont);
        applyAlignment(pasteDoc,QTextCursor(&pasteDoc),Qt::AlignHCenter);
        applyRowFactor(pasteDoc,QTextCursor(&pasteDoc),2.0);
        pasteDoc.clearUndoRedoStacks();
        auto pasteCursor=select(pasteDoc,1,1);
        QMimeData pasteMime;pasteMime.setText(QStringLiteral("X\r\n\r\nY😀"));pasteMime.setHtml(QStringLiteral("<b>not authoritative</b>"));
        check(pasteScript(pasteCursor,pasteMime,false)==PasteResult::Plain&&pasteDoc.toPlainText()==QStringLiteral("앞X\n\nY😀뒤"),"plain paste preserves unicode and normalizes line endings");
        check(pasteDoc.blockCount()==3&&rowFactor(pasteDoc.begin().next())==2.0&&pasteDoc.begin().next().blockFormat().alignment()==Qt::AlignHCenter,"pasted paragraphs inherit destination row and alignment");
        pasteDoc.undo();check(pasteDoc.toPlainText()==QStringLiteral("앞뒤")&&!pasteDoc.isUndoAvailable(),"multiline plain paste one undo");
        pasteCursor=select(pasteDoc,1,1);
        pasteMime.setText(QStringLiteral("XY"));pasteMime.setHtml(QStringLiteral("<span style='color:#ff0000;font-weight:700;font-size:18pt'>X</span><a href='https://example.invalid/' style='color:#00ff00;font-style:italic'>Y</a>"));
        check(pasteScript(pasteCursor,pasteMime,true)==PasteResult::Rich&&pasteDoc.toPlainText()==QStringLiteral("앞XY뒤"),"rich paste plain content exact");
        const auto pastedX=charAt(pasteDoc,1),pastedY=charAt(pasteDoc,2);
        check(pastedX.foreground().color()==QColor(Qt::red)&&pastedX.fontWeight()==QFont::Bold&&pastedX.intProperty(QTextFormat::FontPixelSize)==24&&pastedY.foreground().color()==QColor(Qt::green)&&pastedY.fontItalic()&&!pastedY.isAnchor(),"rich paste allowlisted styles and no hyperlinks");
        pasteDoc.undo();check(pasteDoc.toPlainText()==QStringLiteral("앞뒤")&&!pasteDoc.isUndoAvailable(),"rich paste one undo");
        pasteDoc.redo();check(pasteDoc.toPlainText()==QStringLiteral("앞XY뒤")&&charAt(pasteDoc,1).foreground().color()==QColor(Qt::red),"rich paste redo restores formats");
        pasteCursor=select(pasteDoc,1,3);pasteMime.setText(QStringLiteral("대체"));pasteMime.setHtml(QStringLiteral("<img src='https://example.invalid/test.png'>"));
        check(pasteScript(pasteCursor,pasteMime,true)==PasteResult::PlainFallback&&pasteDoc.toPlainText()==QStringLiteral("앞대체뒤"),"unsupported rich structure falls back to authoritative plain text");
        pasteCursor=select(pasteDoc,1,3);pasteMime.setText(QString(1000001,QLatin1Char('x')));
        check(pasteScript(pasteCursor,pasteMime,false)==PasteResult::Rejected&&pasteDoc.toPlainText()==QStringLiteral("앞대체뒤")&&pasteCursor.hasSelection(),"oversized paste rejects atomically with selection retained");
        QMimeData imageOnly;imageOnly.setImageData(QImage(2,2,QImage::Format_ARGB32));
        check(pasteScript(pasteCursor,imageOnly,true)==PasteResult::Rejected&&pasteDoc.toPlainText()==QStringLiteral("앞대체뒤"),"image-only paste rejected without mutation");
        TickTiming timing;timing.observeStages({1,2,3,4,5});timing.observeGap(8,true);timing.observeGap(250,true);
        check(timing.playingGaps==0&&timing.pausedGaps==0&&timing.maxTick==15,"timing normal and threshold gaps");
        timing.observeGap(251,false);timing.observeStages({2,3,4,5,6});timing.observeGap(350,true);
        check(timing.playingGaps==1&&timing.pausedGaps==1&&timing.lastLongPlaying&&timing.lastLongGap==350&&timing.lastLongPrevious[4]==6,"timing separates active and idle gaps and previous tick");
        timing.observeToolbar(9);timing.observeToolbar(3);timing.observeCapture(7);timing.observeStages({0,1,0,0,1});
        check(timing.maxGap==350&&timing.maxTick==20&&timing.maxToolbar==9&&timing.maxCapture==7&&timing.maxStage[4]==6,"timing keeps bounded session maxima");
        Playback p;p.setRampSeconds(0);p.setEnd(1000);p.toggle();p.advance(.1);check(std::abs(p.position()-9)<.001,"time based playback");
        p.setSpeed(20);p.advance(.1);check(std::abs(p.position()-27)<.001,"speed change preserves position");
        p.adjust(-100);check(p.speed()==0&&p.mode()==Playback::Mode::Forward&&p.velocity()==0,"normal speed clamps zero and holds active playback");
        const auto hold=p.position(),movingAtHold=p.reading().movingSeconds,elapsedAtHold=p.reading().elapsedSeconds;
        const auto roundAtHold=p.readingRound();p.advance(.2);
        check(p.position()==hold&&p.reading().movingSeconds==movingAtHold&&std::abs(p.reading().elapsedSeconds-elapsedAtHold-.2)<1e-7&&p.readingRound()==roundAtHold,"zero active hold keeps position round and wall-only time");
        p.setSpeed(-5);check(p.speed()==0&&p.mode()==Playback::Mode::Forward,"negative normal input rejected");
        p.setSpeed(10);check(p.mode()==Playback::Mode::Forward&&p.readingRound()==roundAtHold,"positive speed resumes zero active round");
        p.setSpeed(0);p.toggle();p.setSpeed(10);check(p.mode()==Playback::Mode::Paused,"explicit pause at zero prevents autoplay");
        p.setSpeed(0);p.protectedDecrease(2);p.advance(.1);check(p.position()<27&&p.speed()==-2,"protected reverse moves back");
        p.protectedDecrease(2);check(p.speed()==-4,"protected decrement increases reverse magnitude");
        p.adjust(-2);p.setSpeed(-100);check(p.speed()==-4,"ordinary controls cannot deepen reverse");
        p.adjust(2);check(p.speed()==-2&&p.mode()==Playback::Mode::Reverse,"ordinary right slows reverse");
        p.adjust(2);check(p.speed()==0&&p.mode()==Playback::Mode::Reverse&&p.velocity()==0,"reverse crosses exact zero while active");
        p.adjust(2);check(p.speed()==2&&p.mode()==Playback::Mode::Forward,"reverse recovery forward auto resumes");
        p.pause();p.setSpeed(0);p.seek(200);p.protectedDecrease(2);p.toggle();const auto pausedReverse=p.position();p.advance(.1);
        check(p.speed()==-2&&p.mode()==Playback::Mode::Paused&&p.position()==pausedReverse&&p.velocity()==0,"reverse pause preserves signed speed");
        p.protectedDecrease(2);check(p.speed()==-4&&p.mode()==Playback::Mode::Paused,"paused reverse adjustment does not restart");
        p.toggle();p.advance(.1);check(p.speed()==-4&&p.mode()==Playback::Mode::Reverse&&p.position()<pausedReverse,"reverse resumes same signed speed");
        p.stopReverse();check(p.speed()==0&&p.mode()==Playback::Mode::Paused,"explicit reverse safety stops");
        Playback holdSafety;holdSafety.setEnd(1000);holdSafety.seek(200);holdSafety.toggle();holdSafety.setSpeed(0);
        const auto heldRound=holdSafety.readingRound();holdSafety.advance(.4);
        check(holdSafety.mode()==Playback::Mode::Paused&&holdSafety.position()==200&&holdSafety.readingRound()==heldRound,"long stall pauses an active zero hold");
        holdSafety.setSpeed(10);check(holdSafety.mode()==Playback::Mode::Paused,"speed change cannot bypass stall pause");
        holdSafety.toggle();holdSafety.setSpeed(0);holdSafety.reset();
        check(holdSafety.mode()==Playback::Mode::Paused&&holdSafety.position()==0&&!holdSafety.reading().started,"reset disarms active zero and clears round");
        holdSafety.seek(100);holdSafety.protectedDecrease(2);holdSafety.adjust(2);
        check(holdSafety.mode()==Playback::Mode::Reverse&&holdSafety.speed()==0,"protected reverse reaches zero hold");
        holdSafety.toggle();holdSafety.adjust(2);check(holdSafety.mode()==Playback::Mode::Paused&&holdSafety.speed()==2,"explicit pause during reverse zero prevents recovery autoplay");
        std::cout<<"ACTIVE_ZERO_CORE_PASS forward=1 reverse=1 pause=1 reset=1 stall=1 wall_time=1\n";
        p.setSpeed(10);p.toggle();auto before=p.position();p.advance(1);check(p.position()==before&&p.mode()==Playback::Mode::Paused,"stall pauses without jump");
        p.seek(999);p.toggle();p.advance(.1);check(p.position()==1000&&p.mode()==Playback::Mode::Paused,"end clamp");
        // Reading estimates and session accounting are independent of
        // frame frequency, manual movement and wall-clock pauses.
        Playback read;read.setRampSeconds(0);read.setEnd(90);
        auto near=[](double a,double b){return std::abs(a-b)<1e-7;};
        auto est=read.estimate();
        check(est.total&&est.remaining&&near(*est.total,1)&&near(*est.remaining,1)&&!read.reading().started,"initial steady speed estimate");
        read.advance(.2);check(!read.reading().started&&read.reading().elapsedSeconds==0,"idle before start not measured");
        read.toggle();read.advance(.2);read.pause();read.advance(.2);
        check(near(read.reading().movingSeconds,.2)&&near(read.reading().elapsedSeconds,.4),"pause excluded from actual but included in wall");
        read.setSpeed(0);read.advance(.1);check(!read.estimate().total&&!read.estimate().remaining&&near(read.reading().elapsedSeconds,.5),"zero speed unknown estimates and elapsed only");
        read.setSpeed(20);est=read.estimate();
        check(est.total&&est.remaining&&near(*est.total,.5)&&near(*est.remaining,.4),"speed change updates estimates from current position");
        read.toggle();read.advance(.25);read.advance(.25);
        check(read.reading().fullRun()&&near(read.reading().movingSeconds,.6)&&near(read.reading().elapsedSeconds,.9),"natural complete clips final tick and includes prior pauses");
        const auto finished=read.reading();read.advance(5);
        check(near(read.reading().elapsedSeconds,finished.elapsedSeconds)&&near(read.reading().movingSeconds,finished.movingSeconds),"completed record frozen");
        read.toggle();check(read.position()==0&&read.reading().started&&!read.reading().finished&&read.reading().movingSeconds==0,"replay creates new session");
        read.advance(.1);read.manualSeek(80);read.advance(.1);
        check(read.reading().finished&&!read.reading().fullRun()&&read.reading().manual,"manual skip cannot qualify as full run");
        read.reset();read.manualSeek(45);read.toggle();read.advance(.25);
        check(read.reading().finished&&!read.reading().fromStart&&!read.reading().fullRun(),"mid-document start is partial");
        read.reset();read.setSpeed(10);read.toggle();read.advance(.2);
        read.protectedDecrease(10);read.protectedDecrease(2);
        const auto revEstimate=read.estimate();
        check(revEstimate.reverse&&!revEstimate.total&&revEstimate.remaining&&near(*revEstimate.remaining,1),"reverse estimate is time to start");
        read.advance(.1);check(near(read.reading().movingSeconds,.3)&&near(read.reading().elapsedSeconds,.3),"reverse movement included in actual time");
        read.pause();read.advance(.2);read.stopReverse();read.setSpeed(10);read.toggle();
        read.advance(.4);check(read.mode()==Playback::Mode::Paused&&near(read.reading().movingSeconds,.3)&&near(read.reading().elapsedSeconds,.9),"stall adds wall time only");
        read.toggle();read.advance(.1,false);check(read.reading().manual&&near(read.reading().movingSeconds,.3)&&near(read.reading().elapsedSeconds,1),"drag interval excluded from actual");
        read.seek(30);check(read.reading().manual,"internal remap leaves existing manual flag intact");
        read.reset();read.toggle();read.advance(.1);read.seek(15);
        check(!read.reading().manual,"internal seek is not manual");
        read.setEnd(100);check(read.reading().changed&&!read.reading().fullRun(),"changed layout extent invalidates comparable full run");
        read.reset();check(!read.reading().started&&read.reading().movingSeconds==0&&read.reading().elapsedSeconds==0,"go start clears session");
        Playback easedA,easedB;easedA.setEnd(15);easedB.setEnd(15);easedA.toggle();easedB.toggle();
        for(int i=0;i<30&&easedA.mode()!=Playback::Mode::Paused;++i)easedA.advance(.05);
        for(int i=0;i<150&&easedB.mode()!=Playback::Mode::Paused;++i)easedB.advance(.01);
        check(easedA.reading().fullRun()&&easedB.reading().fullRun()&&near(easedA.reading().movingSeconds,easedB.reading().movingSeconds),"eased completion time independent of tick partition");
        std::cout<<"READING_TIME_CORE_PASS estimates=1 pause_zero=1 reverse=1 drag_seek=1 completion=1 stall=1 ramp=1 reset=1\n";
        QTextDocument d;QFont font;font.setPixelSize(40);d.setDefaultFont(font);d.setPlainText(QStringLiteral("안녕하세요 여러분\n\n두 번째 문장\n\n마지막 문장"));
        QTextCharFormat global;global.setFontLetterSpacingType(QFont::AbsoluteSpacing);global.setFontLetterSpacing(1);
        applyCharacter(d,QTextCursor(&d),global);
        QTextCharFormat partial;partial.setFontLetterSpacingType(QFont::AbsoluteSpacing);partial.setFontLetterSpacing(5);partial.setForeground(QColor(Qt::red));partial.setFontWeight(QFont::Bold);
        applyCharacter(d,select(d,0,2),partial);
        check(charAt(d,0).fontLetterSpacing()==5&&charAt(d,3).fontLetterSpacing()==1,"selected character spacing");
        global.setFontLetterSpacing(2);applyCharacter(d,QTextCursor(&d),global);
        check(charAt(d,0).fontLetterSpacing()==2&&charAt(d,3).fontLetterSpacing()==2&&charAt(d,0).foreground().color()==QColor(Qt::red)&&charAt(d,0).fontWeight()==QFont::Bold,"whole setting overwrites only property");
        auto blank=d.begin().next();auto secondBlank=blank.next().next();
        check(setBlankFactor(d,.5)&&blankFactor(d)==.5&&!setBlankFactor(d,.5),"document wide blank factor");
        applyRowFactor(d,select(d,blank.position(),blank.position()+1),2.5);
        applyRowFactor(d,select(d,0,2),2);check(rowFactor(d.begin())==2&&rowFactor(blank.next())==DefaultRowFactor,"selected paragraph row factor");
        QTextDocument styled;styled.setDefaultFont(font);styled.setPlainText(QStringLiteral("ABCDEF"));
        auto unstyled=buildLayout(styled,81);
        QTextCharFormat deco;deco.setFontItalic(true);deco.setFontUnderline(true);deco.setFontStrikeOut(true);deco.setBackground(QColor("#20D040"));
        applyCharacter(styled,select(styled,0,3),deco);
        auto decorated=buildLayout(styled,82);auto decoratedImage=decorated->rows.front().image(decorated->width);
        check(charAt(styled,0).fontItalic()&&charAt(styled,0).fontUnderline()&&charAt(styled,0).fontStrikeOut()&&charAt(styled,0).background().color()==QColor("#20D040")&&!charAt(styled,4).fontItalic()&&charAt(styled,4).background().style()==Qt::NoBrush,"new decorations and background selected only");
        int greenPixels=0;for(int y=0;y<decoratedImage.height();++y)for(int x=0;x<decoratedImage.width();++x)if(decoratedImage.pixelColor(x,y)==QColor("#20D040"))++greenPixels;
        check(greenPixels>30&&decoratedImage!=unstyled->rows.front().image(unstyled->width),"actual text highlight raster and decorations");
        QTextCharFormat clear;clear.setBackground(QBrush(Qt::NoBrush));applyCharacter(styled,select(styled,0,3),clear);
        check(charAt(styled,0).background().style()==Qt::NoBrush&&charAt(styled,0).fontUnderline(),"clear highlight retains other decorations");
        auto s=buildLayout(d,1);check(s->rows.size()>=5&&s->end>0,"native layout");
        int count=0;for(auto &r:s->rows)if(r.blank)++count;
        check(count==2,"explicit blank rows preserved");
        check(std::abs(s->rowHeightFor(blank.position())/s->rowHeightFor(secondBlank.position())-2.5/DefaultRowFactor)<.001,"selected row factor adjusts only its blank height");
        QTextDocument fresh;fresh.setDefaultFont(font);fresh.setPlainText(QStringLiteral("A"));setBlankFactor(fresh,.7);
        QTextCursor newLines(&fresh);newLines.movePosition(QTextCursor::End);newLines.insertBlock();newLines.insertBlock();newLines.insertText(QStringLiteral("B"));
        auto freshLayout=buildLayout(fresh,91);check(freshLayout->rows[1].blank&&freshLayout->input.blocks[1].blankFactor==.7,"new Enter blank uses current global setting");
        fresh.setPlainText(QStringLiteral("A\n\nB"));check(blankFactor(fresh)==.7,"global blank survives script replacement");
        setBlankFactor(fresh,0);auto zero=buildLayout(fresh,92);check(zero->rows[1].blank&&zero->rows[1].height==0,"global zero height supported");
        check(s->step(0,1)>0&&s->positionFor(s->anchorAt(s->step(0,1)))==s->step(0,1),"line navigation uses layout coordinates");
        QTextDocument longLine;longLine.setDefaultFont(font);longLine.setPlainText(QString(500,QChar(0xac00)));auto wrap=buildLayout(longLine,2);check(wrap->rows.size()>1,"automatic wrap creates visual rows");
        check(wrap->rows.front().enter==false&&wrap->rows.back().enter==false,"automatic wrap is not Enter");
        check(s->generation==1&&wrap->generation==2,"snapshot revisions immutable");
        Playback smooth,split;smooth.setEnd(10000);split.setEnd(10000);smooth.toggle();split.toggle();
        smooth.advance(.2);for(int i=0;i<20;++i)split.advance(.01);
        check(std::abs(smooth.position()-split.position())<1e-8&&smooth.position()>0&&smooth.position()<18,"eased motion independent of frame intervals");
        const auto velocity=smooth.velocity();smooth.setSpeed(2);smooth.advance(.02);
        check(smooth.velocity()<velocity&&smooth.velocity()>18,"smooth positive deceleration");
        const auto stopped=smooth.position();smooth.setSpeed(0);smooth.advance(.1);
        check(smooth.position()==stopped&&smooth.velocity()==0,"zero immediate stop despite easing");
        smooth.seek(50);smooth.protectedDecrease(2);smooth.advance(.1);smooth.stopReverse();const auto rev=smooth.position();smooth.advance(.1);
        check(rev<50&&smooth.position()==rev&&smooth.speed()==0,"reverse safety immediate stop despite easing");
        smooth.seek(100);smooth.protectedDecrease(2);smooth.advance(.3);check(smooth.position()==100&&smooth.speed()==0&&smooth.mode()==Playback::Mode::Paused,"long stall still stops reverse safely");
        Playback signedSpeed;signedSpeed.setEnd(1000);signedSpeed.seek(500);signedSpeed.setSpeed(3);signedSpeed.protectedDecrease(2);
        check(signedSpeed.speed()==1,"protected decrease from positive");signedSpeed.protectedDecrease(2);check(signedSpeed.speed()==0,"odd positive crosses exact zero");
        signedSpeed.protectedDecrease(2);for(int i=0;i<100;++i)signedSpeed.protectedDecrease(2);
        check(signedSpeed.speed()==-100,"reverse lower bound");signedSpeed.seek(1);signedSpeed.advance(.2);check(signedSpeed.position()==0&&signedSpeed.speed()==0&&signedSpeed.mode()==Playback::Mode::Paused,"reverse start clamp");
        QImage alphaFixture(256,2,QImage::Format_ARGB32_Premultiplied);
        for(int y=0;y<2;++y){auto *p=reinterpret_cast<QRgb*>(alphaFixture.scanLine(y));for(int x=0;x<256;++x)p[x]=qPremultiply(qRgba(231,43,119,x));}
        Row exact;exact.rasterHeight=2;exact.raster=packRowImage(alphaFixture);
        check(exact.raster[0]=='A'&&exact.image(256)==alphaFixture,"exact compact alpha palette all 256 values");
        QImage mixed(4,2,QImage::Format_ARGB32_Premultiplied);mixed.fill(Qt::transparent);
        mixed.setPixel(0,0,qRgb(255,0,0));mixed.setPixel(1,0,qRgb(0,0,255));
        exact.raster=packRowImage(mixed);
        check(exact.raster[0]=='R'&&exact.image(4)==mixed,"mixed colors same alpha lossless raw fallback");
        exact.raster=packRowImage(alphaFixture,false);
        check(exact.raster[0]=='R'&&exact.image(256)==alphaFixture,"reference full raster lossless");
        exact.raster[1]=char(0x7f);check(exact.image(256).isNull(),"invalid raster size header rejected");
        exact.raster=QByteArray("Xbad!");check(exact.image(256).isNull(),"invalid raster mode rejected");
        QImage sparse(320,80,QImage::Format_ARGB32_Premultiplied);sparse.fill(Qt::transparent);
        for(int y=20;y<32;++y)for(int x=100;x<118;++x)sparse.setPixel(x,y,qPremultiply(qRgba(222,17,91,(x+y)%255)));
        Row cropFixture;cropFixture.rasterHeight=sparse.height();cropFixture.raster=packLayoutRowImage(sparse);
        QPoint cropOrigin;const auto smallTexture=cropFixture.textureImage(sparse.width(),cropOrigin);
        check(cropFixture.raster[0]=='C'&&cropFixture.image(sparse.width())==sparse&&cropOrigin==QPoint(98,18)&&smallTexture.size()==QSize(22,16),"cropped alpha texture exact full reconstruction and transparent guard");
        sparse.setPixel(105,25,qRgb(255,0,0));sparse.setPixel(106,25,qRgb(0,255,0));
        cropFixture.raster=packLayoutRowImage(sparse);
        check(cropFixture.raster[0]=='C'&&cropFixture.raster[17]=='R'&&cropFixture.image(sparse.width())==sparse,"cropped mixed color raster lossless fallback");
        auto validCrop=cropFixture.raster;cropFixture.raster[1]=char(0xff);
        check(cropFixture.image(sparse.width()).isNull(),"malformed crop bounds rejected");
        cropFixture.raster=validCrop;cropFixture.raster[17]='C';
        check(cropFixture.image(sparse.width()).isNull(),"nested crop rejected");
        cropFixture.raster=validCrop.left(16);
        check(cropFixture.image(sparse.width()).isNull(),"truncated crop rejected");
        auto original=s;auto unchanged=buildLayout(captureLayout(d),3,960,540,60,original);
        check(unchanged->reusedBlocks==d.blockCount()&&unchanged->compressedBytes==original->compressedBytes,"all unchanged blocks reuse compressed rows");
        auto raster=unchanged->rows.front().image(unchanged->width);
        check(!raster.isNull()&&raster.height()==unchanged->rows.front().rasterHeight,"lossless row decode");
        QTextCursor edit(&d);edit.setPosition(0);edit.insertText(QStringLiteral("추가\n"));
        auto updated=buildLayout(captureLayout(d),4,960,540,60,unchanged);
        check(updated->reusedBlocks>=d.blockCount()-2,"shifted unchanged suffix reuse");
        QVector<TextEdit> edits{{0,0,3}};
        const int anchor=unchanged->input.blocks[2].offset;
        check(mapOffset(anchor,edits)==anchor+3&&mapOffset(5,{{2,5,1}})==3&&mapOffset(5,{{0,10,10}})==5,"edit journal logical offsets");
        const double oldPos=unchanged->positionFor(anchor)+unchanged->rowHeightFor(anchor)*.25;
        const double newPos=remapPosition(*unchanged,*updated,oldPos,edits);
        check(std::abs(newPos-(updated->positionFor(anchor+3)+updated->rowHeightFor(anchor+3)*.25))<.01,"read anchor remap at publication");
        auto range=updated->visibleRange(0,540);check(range.first==0&&range.second>0&&range.second<=updated->rows.size(),"binary visible range");
        QTextDocument large;large.setDefaultFont(font);QString script;
        for(int i=0;script.size()<100000;++i)script+=QStringLiteral("%1 한글과 English 123 다양한 문장입니다. 송출 화면을 확인합니다.\n\n").arg(i);
        large.setPlainText(script);
        QElapsedTimer timer;timer.start();AsyncLayout worker;
        worker.start(captureLayout(large),10);worker.cancel();
        auto waitResult=[&](){std::optional<LayoutResult> result;QElapsedTimer timeout;timeout.start();while(!(result=worker.poll())&&timeout.elapsed()<120000)QThread::msleep(5);if(!result)throw std::runtime_error("worker timed out");return *result;};
        auto cancelled=waitResult();check(cancelled.generation==10&&(cancelled.cancelled||cancelled.snapshot),"superseded worker completes or cancels");
        worker.start(captureLayout(large),11);auto full=waitResult();
        check(full.snapshot&&full.snapshot->generation==11&&full.snapshot->input.blocks.size()==large.blockCount(),"100k mixed text async layout");
        check(full.snapshot->compressedBytes<128ll*1024*1024&&full.snapshot->rawBytes>full.snapshot->compressedBytes,"compressed cache bounds and reduction");
        std::cout<<"METRICS chars="<<script.size()<<" rows="<<full.snapshot->rows.size()<<" raw="<<full.snapshot->rawBytes<<" compressed="<<full.snapshot->compressedBytes<<" worker_ms="<<full.milliseconds<<" total_ms="<<timer.elapsed()<<"\n";
        // Measure identical text/style and geometry against the prior full ARGB codec.
        // No reuse; same platform/run. Record measurements, do not assume a speedup.
        QElapsedTimer referenceTimer;referenceTimer.start();
        auto reference=buildLayout(captureLayout(large),13,960,540,60,{},nullptr,false,false);
        const double referenceMs=referenceTimer.nsecsElapsed()/1e6;
        check(reference->rows.size()==full.snapshot->rows.size()&&reference->end==full.snapshot->end&&reference->rawBytes==full.snapshot->rawBytes&&full.snapshot->compactRows>0,"compact reference layout equivalence");
        bool equal=true;
        for(qsizetype i=0;i<reference->rows.size();++i){
            const auto &x=reference->rows[i],&y=full.snapshot->rows[i];
            if(x.offset!=y.offset||x.length!=y.length||x.y!=y.y||x.height!=y.height||x.enterX!=y.enterX||x.enter!=y.enter||x.blank!=y.blank||x.rasterHeight!=y.rasterHeight){equal=false;break;}
            if(i%97==0||i==reference->rows.size()-1){if(x.image(reference->width)!=y.image(full.snapshot->width)){equal=false;break;}}
        }
        check(equal,"100k all row geometry and sampled raster equality");
        std::cout<<"CODEC_METRICS reference_ms="<<referenceMs<<" compact_worker_ms="<<full.milliseconds<<" reference_bytes="<<reference->compressedBytes<<" compact_bytes="<<full.snapshot->compressedBytes<<" indexed_rows="<<full.snapshot->compactRows<<" raw_rows="<<full.snapshot->rawRows<<"\n";
        reference.reset();
        // Geometry-only changes must reuse exact existing raster bytes, not
        // regenerate text. Compare every row to a fresh reference.
        auto geometryInput=captureLayout(large);
        for(auto &b:geometryInput.blocks){b.rowFactor=2.3;b.blankFactor=b.text.trimmed().isEmpty()?.7:DefaultBlankFactor;}
        QElapsedTimer geometryTimer;geometryTimer.start();
        auto geometry=buildLayout(geometryInput,21,960,540,60,full.snapshot);
        const double geometryMs=geometryTimer.nsecsElapsed()/1e6;
        geometryTimer.restart();
        auto geometryReference=buildLayout(geometryInput,22,960,540,60,{},nullptr,true,false);
        const double geometryReferenceMs=geometryTimer.nsecsElapsed()/1e6;
        bool geometryEqual=geometry->rows.size()==geometryReference->rows.size()&&geometry->spans.size()==geometryReference->spans.size()&&geometry->end==geometryReference->end;
        for(qsizetype i=0;i<geometry->rows.size()&&geometryEqual;++i){
            const auto &x=geometry->rows[i],&y=geometryReference->rows[i];
            geometryEqual=x.offset==y.offset&&x.length==y.length&&x.y==y.y&&x.height==y.height&&x.enterX==y.enterX&&x.blank==y.blank&&x.enter==y.enter&&x.rasterHeight==y.rasterHeight&&x.raster==y.raster&&x.naturalHeight==y.naturalHeight;
        }
        for(qsizetype i=0;i<geometry->spans.size()&&geometryEqual;++i){
            const auto &x=geometry->spans[i],&y=geometryReference->spans[i];geometryEqual=x.first==y.first&&x.count==y.count&&x.y==y.y&&x.height==y.height;
        }
        check(geometryEqual&&geometry->geometryReuseBlocks==geometryInput.blocks.size()&&geometry->reusedBlocks==geometryInput.blocks.size(),"100k geometry-only spacing exact fresh reference and raster reuse");
        check(geometry->compressedBytes==full.snapshot->compressedBytes&&geometry->end!=full.snapshot->end,"geometry-only change retains pixel cache and adjusts document extent");
        std::cout<<"GEOMETRY_METRICS reuse_ms="<<geometryMs<<" fresh_serial_ms="<<geometryReferenceMs<<" reused_blocks="<<geometry->geometryReuseBlocks<<"\n";
        geometry.reset();geometryReference.reset();
        // Mixed decorated text and blank zero need the same guarantees.
        auto mixedInput=captureLayout(d);
        auto mixedBefore=buildLayout(mixedInput,23);
        for(auto &b:mixedInput.blocks){b.rowFactor=2.1;if(b.text.trimmed().isEmpty())b.blankFactor=0;}
        auto mixedGeometry=buildLayout(mixedInput,24,960,540,60,mixedBefore);
        auto mixedReference=buildLayout(mixedInput,25);
        bool mixedEqual=mixedGeometry->rows.size()==mixedReference->rows.size()&&mixedGeometry->end==mixedReference->end;
        for(qsizetype i=0;i<mixedGeometry->rows.size()&&mixedEqual;++i){
            const auto &x=mixedGeometry->rows[i],&y=mixedReference->rows[i];mixedEqual=x.y==y.y&&x.height==y.height&&x.raster==y.raster;
        }
        check(mixedEqual&&mixedGeometry->geometryReuseBlocks==mixedInput.blocks.size(),"mixed formatting and zero blank exact geometry reuse");
        // Same captured value input, same compact codec, only lane policy differs.
        auto captured=captureLayout(large);
        QElapsedTimer lanes;lanes.start();
        auto serialCompact=buildLayout(captured,14,960,540,60,{},nullptr,true,false);
        const double serialMs=lanes.nsecsElapsed()/1e6;
        lanes.restart();
        auto parallelCompact=buildLayout(std::move(captured),15,960,540,60,{},nullptr,true,true);
        const double parallelMs=lanes.nsecsElapsed()/1e6;
        check(serialCompact->rows.size()==parallelCompact->rows.size()&&serialCompact->spans.size()==parallelCompact->spans.size()&&serialCompact->end==parallelCompact->end&&serialCompact->compressedBytes==parallelCompact->compressedBytes,"parallel compact snapshot bounds and extent match serial");
        bool lanesEqual=true;
        for(qsizetype i=0;i<serialCompact->rows.size();++i){
            const auto &x=serialCompact->rows[i],&y=parallelCompact->rows[i];
            if(x.offset!=y.offset||x.length!=y.length||x.y!=y.y||x.height!=y.height||x.enterX!=y.enterX||x.enter!=y.enter||x.blank!=y.blank||x.rasterHeight!=y.rasterHeight||x.raster!=y.raster){lanesEqual=false;break;}
        }
        for(qsizetype i=0;i<serialCompact->spans.size()&&lanesEqual;++i){
            const auto &x=serialCompact->spans[i],&y=parallelCompact->spans[i];
            if(x.first!=y.first||x.count!=y.count||x.y!=y.y||x.height!=y.height)lanesEqual=false;
        }
        check(lanesEqual,"parallel all row geometry, compressed pixels and paragraph spans identical");
        std::cout<<"LANE_METRICS serial_ms="<<serialMs<<" parallel_ms="<<parallelMs<<" parallel_batches="<<parallelCompact->parallelBatches<<" bytes="<<parallelCompact->compressedBytes<<"\n";
        // Same compact encoder, same sequential lane policy, only crop differs.
        auto cropInput=captureLayout(large);QElapsedTimer cropTimer;cropTimer.start();
        auto uncropped=buildLayout(cropInput,31,960,540,60,{},nullptr,true,false,false);
        const double uncroppedMs=cropTimer.nsecsElapsed()/1e6;
        cropTimer.restart();auto cropped=buildLayout(std::move(cropInput),32,960,540,60,{},nullptr,true,false,true);
        const double croppedMs=cropTimer.nsecsElapsed()/1e6;
        bool cropEqual=uncropped->rows.size()==cropped->rows.size()&&uncropped->end==cropped->end&&uncropped->spans.size()==cropped->spans.size();
        qsizetype textureFull=0,textureCrop=0;
        for(qsizetype i=0;i<cropped->rows.size()&&cropEqual;++i){
            const auto &x=uncropped->rows[i],&y=cropped->rows[i];
            cropEqual=x.offset==y.offset&&x.length==y.length&&x.y==y.y&&x.height==y.height&&x.enterX==y.enterX&&x.blank==y.blank&&x.enter==y.enter&&x.rasterHeight==y.rasterHeight&&x.naturalHeight==y.naturalHeight;
            if(!y.raster.isEmpty()){QPoint origin;auto texture=y.textureImage(cropped->width,origin);textureFull+=qsizetype(cropped->width)*y.rasterHeight*4;textureCrop+=texture.sizeInBytes();cropEqual=cropEqual&&!texture.isNull()&&x.image(uncropped->width)==y.image(cropped->width);}
        }
        check(cropEqual&&cropped->croppedRows>0&&textureCrop<textureFull,"100k all row pixel equality and reduced texture upload area");
        std::cout<<"CROP_METRICS uncropped_ms="<<uncroppedMs<<" cropped_ms="<<croppedMs<<" uncropped_bytes="<<uncropped->compressedBytes<<" cropped_bytes="<<cropped->compressedBytes<<" full_texture_bytes="<<textureFull<<" cropped_texture_bytes="<<textureCrop<<" cropped_rows="<<cropped->croppedRows<<"\n";
        serialCompact.reset();parallelCompact.reset();uncropped.reset();cropped.reset();
        // Whole color change with a compatible previous snapshot: every ink
        // block is invalidated, but default font and geometry remain unchanged.
        // Use the identical exact Qt drawing path, compare to serial reuse.
        auto colorInput=captureLayout(large);
        for(auto &b:colorInput.blocks)for(auto &f:b.formats)f.format.setForeground(QColor("#28D9F2"));
        QElapsedTimer colorTimer;colorTimer.start();
        auto serialColor=buildLayout(colorInput,33,960,540,60,full.snapshot,nullptr,true,false);
        const double serialColorMs=colorTimer.nsecsElapsed()/1e6;
        colorTimer.restart();
        auto parallelColor=buildLayout(colorInput,34,960,540,60,full.snapshot);
        const double parallelColorMs=colorTimer.nsecsElapsed()/1e6;
        bool colorEqual=serialColor->rows.size()==parallelColor->rows.size()&&serialColor->spans.size()==parallelColor->spans.size()&&serialColor->end==parallelColor->end;
        for(qsizetype i=0;i<serialColor->rows.size()&&colorEqual;++i){
            const auto &a=serialColor->rows[i],&b=parallelColor->rows[i];
            colorEqual=a.offset==b.offset&&a.length==b.length&&a.y==b.y&&a.height==b.height&&a.enterX==b.enterX&&a.blank==b.blank&&a.enter==b.enter&&a.naturalHeight==b.naturalHeight&&a.rasterHeight==b.rasterHeight&&a.raster==b.raster;
        }
        for(qsizetype i=0;i<serialColor->spans.size()&&colorEqual;++i){
            const auto &a=serialColor->spans[i],&b=parallelColor->spans[i];
            colorEqual=a.first==b.first&&a.count==b.count&&a.y==b.y&&a.height==b.height;
        }
        check(colorEqual&&serialColor->rows.front().raster!=full.snapshot->rows.front().raster,"100k foreground bulk path exact serial pixels and geometry");
        const auto selectedPolicy=chooseRasterPolicy(int(colorInput.blocks.size()),std::thread::hardware_concurrency());
        check(parallelColor->parallelLanes<=selectedPolicy.lanes&&(selectedPolicy.lanes==1||parallelColor->parallelBatches>0),"compatible whole foreground change uses bounded adaptive lanes");
        colorTimer.restart();
        auto twoColor=buildLayout(colorInput,36,960,540,60,full.snapshot,nullptr,true,true,true,true,2);
        const double twoColorMs=colorTimer.nsecsElapsed()/1e6;
        bool twoEqual=twoColor->rows.size()==serialColor->rows.size()&&twoColor->spans.size()==serialColor->spans.size()&&twoColor->end==serialColor->end&&twoColor->compressedBytes==serialColor->compressedBytes&&twoColor->parallelLanes<=2;
        for(qsizetype i=0;i<twoColor->rows.size()&&twoEqual;++i){
            const auto &a=twoColor->rows[i],&b=serialColor->rows[i];
            twoEqual=a.offset==b.offset&&a.length==b.length&&a.y==b.y&&a.height==b.height&&a.enterX==b.enterX&&a.blank==b.blank&&a.enter==b.enter&&a.naturalHeight==b.naturalHeight&&a.rasterHeight==b.rasterHeight&&a.raster==b.raster;
        }
        for(qsizetype i=0;i<twoColor->spans.size()&&twoEqual;++i){
            const auto &a=twoColor->spans[i],&b=serialColor->spans[i];twoEqual=a.first==b.first&&a.count==b.count&&a.y==b.y&&a.height==b.height;
        }
        check(twoEqual,"two-lane cap and adaptive path match exact serial geometry and pixels");
        std::cout<<"ADAPTIVE_METRICS logical_cpus="<<std::thread::hardware_concurrency()<<" policy_lanes="<<selectedPolicy.lanes<<" actual_lanes="<<parallelColor->parallelLanes<<" batch_blocks="<<selectedPolicy.batchBlocks<<" serial_ms="<<serialColorMs<<" capped_two_ms="<<twoColorMs<<" adaptive_ms="<<parallelColorMs<<" capped_actual_lanes="<<twoColor->parallelLanes<<"\n";
        twoColor.reset();
        std::cout<<"COLOR_METRICS serial_ms="<<serialColorMs<<" parallel_ms="<<parallelColorMs<<" parallel_batches="<<parallelColor->parallelBatches<<" bytes="<<parallelColor->compressedBytes<<"\n";
        // Same format run boundaries and all non-foreground properties
        // must match. Compare the reused geometry plus freshly shaped/drawn
        // complete raster result against the existing independent serial result.
        colorTimer.restart();
        auto reusedPlan=reuseForegroundGeometry(colorInput,37,full.snapshot);
        const double reusedPlanMs=colorTimer.nsecsElapsed()/1e6;
        check(reusedPlan&&!reusedPlan->rasterComplete&&reusedPlan->planReuseBlocks==colorInput.blocks.size()&&reusedPlan->compressedBytes==0&&reusedPlan->preparedRows.isEmpty(),"foreground-only plan reuses geometry without old pixels");
        RasterAssembly recolorAssembly(reusedPlan);
        for(int i=0;i<reusedPlan->spans.size();i+=32)recolorAssembly.add(rasterizeBlocks(reusedPlan,i,std::min(32,int(reusedPlan->spans.size())-i)));
        auto recolored=recolorAssembly.finish();
        bool recolorExact=recolored->rows.size()==serialColor->rows.size()&&recolored->spans.size()==serialColor->spans.size()&&recolored->end==serialColor->end&&recolored->compressedBytes==serialColor->compressedBytes&&recolored->rawBytes==serialColor->rawBytes;
        for(qsizetype i=0;i<recolored->rows.size()&&recolorExact;++i){
            const auto &a=recolored->rows[i],&b=serialColor->rows[i];
            recolorExact=a.offset==b.offset&&a.length==b.length&&a.y==b.y&&a.height==b.height&&a.enterX==b.enterX&&a.blank==b.blank&&a.enter==b.enter&&a.naturalHeight==b.naturalHeight&&a.rasterHeight==b.rasterHeight&&a.raster==b.raster;
        }
        for(qsizetype i=0;i<recolored->spans.size()&&recolorExact;++i){
            const auto &a=recolored->spans[i],&b=serialColor->spans[i];recolorExact=a.first==b.first&&a.count==b.count&&a.y==b.y&&a.height==b.height;
        }
        check(recolorExact,"foreground-only reused geometry and fresh rasters exactly match serial reference");
        auto rejected=colorInput;rejected.blocks.front().formats.front().format.setFontLetterSpacing(8);
        check(!reuseForegroundGeometry(rejected,38,full.snapshot),"foreground geometry reuse rejects tracking change");
        rejected=colorInput;rejected.blocks.front().formats.front().length-=1;
        check(!reuseForegroundGeometry(rejected,38,full.snapshot),"foreground geometry reuse rejects format run boundary change");
        rejected=colorInput;rejected.blocks.front().rowFactor+=.2;
        check(!reuseForegroundGeometry(rejected,38,full.snapshot),"foreground geometry reuse rejects row spacing change");
        rejected=colorInput;rejected.blocks.front().text+="X";
        check(!reuseForegroundGeometry(rejected,38,full.snapshot),"foreground geometry reuse rejects text change");
        std::atomic_bool stopReuse{true};bool reuseCancelled=false;
        try{reuseForegroundGeometry(colorInput,38,full.snapshot,960,540,60,&stopReuse);}catch(const LayoutCancelled&){reuseCancelled=true;}
        check(reuseCancelled,"foreground geometry reuse honors cancellation");
        std::cout<<"FOREGROUND_PLAN_METRICS reuse_ms="<<reusedPlanMs<<" blocks="<<reusedPlan->planReuseBlocks<<" rows="<<reusedPlan->rows.size()<<" full_fresh_rasters_ms="<<colorTimer.nsecsElapsed()/1e6<<"\n";
        recolored.reset();reusedPlan.reset();serialColor.reset();parallelColor.reset();
        // A single changed ink block must not sacrifice the old raster cache.
        auto partialColor=captureLayout(large);
        partialColor.blocks.front().formats.front().format.setForeground(QColor(Qt::red));
        auto colorPartial=buildLayout(std::move(partialColor),35,960,540,60,full.snapshot);
        check(colorPartial->parallelBatches==0&&colorPartial->reusedBlocks>=large.blockCount()-1&&colorPartial->rows.front().raster!=full.snapshot->rows.front().raster,"partial color keeps incremental raster reuse");
        colorPartial.reset();
        // R10C1: exact whole geometry, current screen raster first, then
        // independent background ranges. No partial plan is published.
        auto planInput=captureLayout(large);
        QElapsedTimer planTimer;planTimer.start();
        auto plan=buildLayoutGeometry(planInput,41);
        const double planMs=planTimer.nsecsElapsed()/1e6;
        planTimer.restart();
        const auto serialPlan=buildLayout(planInput,41,960,540,60,{},nullptr,true,false,true,false);
        const double serialPlanMs=planTimer.nsecsElapsed()/1e6;
        bool planEqual=plan->rows.size()==serialPlan->rows.size()&&plan->spans.size()==serialPlan->spans.size()&&plan->end==serialPlan->end&&plan->contentEnd==serialPlan->contentEnd&&plan->rawBytes==serialPlan->rawBytes&&plan->compressedBytes==0&&serialPlan->compressedBytes==0&&plan->enterImage==serialPlan->enterImage;
        for(qsizetype i=0;i<plan->rows.size()&&planEqual;++i){
            const auto &x=plan->rows[i],&y=serialPlan->rows[i];
            planEqual=x.offset==y.offset&&x.length==y.length&&x.y==y.y&&x.height==y.height&&x.enterX==y.enterX&&x.enter==y.enter&&x.blank==y.blank&&x.rasterHeight==y.rasterHeight&&x.naturalHeight==y.naturalHeight&&x.raster.isEmpty()&&y.raster.isEmpty();
        }
        for(qsizetype i=0;i<plan->spans.size()&&planEqual;++i){
            const auto &x=plan->spans[i],&y=serialPlan->spans[i];
            planEqual=x.first==y.first&&x.count==y.count&&x.y==y.y&&x.height==y.height;
        }
        const auto planPolicy=chooseRasterPolicy(int(planInput.blocks.size()),std::thread::hardware_concurrency());
        check(planEqual,"parallel geometry plan exact serial rows spans extent and marker");
        check(plan->parallelLanes<=planPolicy.lanes&&plan->parallelLanes*std::max(1,plan->parallelBatchBlocks)<=64,"geometry planning obeys bounded lane and wave policy");
#if defined(Q_OS_MACOS)
        check(plan->parallelLanes==1&&plan->parallelBatches==0,"macOS live geometry plan avoids measured parallel overhead");
#endif
        std::cout<<"GEOMETRY_PLAN_METRICS serial_ms="<<serialPlanMs<<" adaptive_ms="<<planMs<<" actual_lanes="<<plan->parallelLanes<<" batches="<<plan->parallelBatches<<" batch_blocks="<<plan->parallelBatchBlocks<<"\n";
        check(!plan->rasterComplete&&plan->compressedBytes==0&&plan->rows.size()==full.snapshot->rows.size()&&plan->end==full.snapshot->end&&plan->rawBytes==full.snapshot->rawBytes,"100k geometry plan has full extent and no row images");
        const double current=plan->positionFor(plan->input.blocks[plan->input.blocks.size()/2].offset);
        auto priority=priorityBlockRange(*plan,current);
        auto visible=plan->visibleRange(current-plan->height/2.0,current+plan->height/2.0);
        check(priority.first>0&&priority.second<plan->spans.size()&&priority.first<priority.second&&plan->spans[priority.first].first<=visible.first&&plan->spans[priority.second-1].first+plan->spans[priority.second-1].count>=visible.second,"middle viewport and prefetch covered by first raster batch");
        auto nearStart=priorityBlockRange(*plan,0),nearEnd=priorityBlockRange(*plan,plan->end);
        check(nearStart.first==0&&nearEnd.second==plan->spans.size(),"priority covers beginning and end");
        RasterAssembly assembly(plan);
        bool incompleteRejected=false;
        try{assembly.finish();}catch(const std::runtime_error&){incompleteRejected=true;}
        check(incompleteRejected,"incomplete raster plan cannot publish");
        planTimer.restart();
        auto firstBatch=rasterizeBlocks(plan,priority.first,priority.second-priority.first);
        assembly.add(firstBatch);
        auto immutableViewport=assembly.view();
        check(!immutableViewport->rasterComplete&&immutableViewport->viewportReady(current)&&!immutableViewport->viewportReady(0),"partial view covers only ready viewport");
        const double visibleMs=planTimer.nsecsElapsed()/1e6;
        auto prepared=prepareViewportTextures(immutableViewport,current);
        bool preparedExact=!prepared->preparedRows.isEmpty()&&prepared->preparedBytes<=16ll*1024*1024&&prepared->compressedBytes==immutableViewport->compressedBytes&&immutableViewport->preparedRows.isEmpty();
        qsizetype decodedBytes=0;
        for(const auto &p:prepared->preparedRows){
            QPoint origin;const auto reference=immutableViewport->rows[p.row].textureImage(immutableViewport->width,origin);
            preparedExact=preparedExact&&p.origin==origin&&p.image==reference&&prepared->preparedTexture(p.row)==&p;
            decodedBytes+=p.image.sizeInBytes();
        }
        check(preparedExact&&decodedBytes==prepared->preparedBytes,"worker decoded viewport exact cropped images and bounded immutable cache");
        auto limited=prepareViewportTextures(immutableViewport,current,nullptr,0);
        check(limited->preparedRows.isEmpty()&&limited->preparedBytes==0&&limited->viewportReady(current),"zero decoded budget retains compressed fallback");
        std::atomic_bool stopDecode{true};bool decodeCancelled=false;
        try{prepareViewportTextures(immutableViewport,current,&stopDecode);}catch(const LayoutCancelled&){decodeCancelled=true;}
        check(decodeCancelled,"viewport decode honors cancellation");
        bool duplicateRejected=false;
        try{assembly.add(firstBatch);}catch(const std::runtime_error&){duplicateRejected=true;}
        check(duplicateRejected&&assembly.readyBlocks()==priority.second-priority.first,"duplicate batch rejected without changing readiness");
        // Same input and generation are insufficient: identity must match.
        auto anotherPlan=buildLayoutGeometry(planInput,41);
        bool wrongPlanRejected=false;
        try{assembly.add(rasterizeBlocks(anotherPlan,0,1));}catch(const std::runtime_error&){wrongPlanRejected=true;}
        check(wrongPlanRejected,"same-generation different plan batch rejected");
        anotherPlan.reset();
        std::atomic_bool stopRaster{true};bool rasterCancelled=false,planCancelled=false;
        try{rasterizeBlocks(plan,0,1,&stopRaster);}catch(const LayoutCancelled&){rasterCancelled=true;}
        try{buildLayoutGeometry(planInput,42,960,540,60,&stopRaster);}catch(const LayoutCancelled&){planCancelled=true;}
        check(rasterCancelled&&planCancelled,"geometry and raster stages honor cancellation");
        planTimer.restart();
        auto fillRange=[&](int lo,int hi){
            for(int i=lo;i<hi;i+=32)assembly.add(rasterizeBlocks(plan,i,std::min(32,hi-i)));
        };
        // Deliberately finish out of document order to validate index identity.
        fillRange(priority.second,int(plan->spans.size()));fillRange(0,priority.first);
        const double remainderMs=planTimer.nsecsElapsed()/1e6;
        auto completed=assembly.finish();
        check(!immutableViewport->rasterComplete&&!immutableViewport->viewportReady(0)&&completed->viewportReady(0),"published partial view remains immutable during background assembly");
        bool stagedEqual=completed->rasterComplete&&completed->rows.size()==full.snapshot->rows.size()&&completed->spans.size()==full.snapshot->spans.size()&&completed->end==full.snapshot->end&&completed->compressedBytes==full.snapshot->compressedBytes&&completed->rawBytes==full.snapshot->rawBytes&&completed->croppedRows==full.snapshot->croppedRows&&completed->compactRows==full.snapshot->compactRows&&completed->rawRows==full.snapshot->rawRows;
        for(qsizetype i=0;i<completed->rows.size()&&stagedEqual;++i){
            const auto &a=completed->rows[i],&b=full.snapshot->rows[i];
            stagedEqual=a.offset==b.offset&&a.length==b.length&&a.y==b.y&&a.height==b.height&&a.enterX==b.enterX&&a.blank==b.blank&&a.enter==b.enter&&a.rasterHeight==b.rasterHeight&&a.naturalHeight==b.naturalHeight&&a.raster==b.raster;
        }
        for(qsizetype i=0;i<completed->spans.size()&&stagedEqual;++i){
            const auto &a=completed->spans[i],&b=full.snapshot->spans[i];
            stagedEqual=a.first==b.first&&a.count==b.count&&a.y==b.y&&a.height==b.height;
        }
        check(stagedEqual,"100k staged geometry and priority raster assembly exact full reference");
        std::cout<<"STAGED_METRICS geometry_ms="<<planMs<<" priority_raster_ms="<<visibleMs<<" remaining_raster_ms="<<remainderMs<<" priority_blocks="<<priority.second-priority.first<<" total_blocks="<<plan->spans.size()<<" bytes="<<completed->compressedBytes<<"\n";
        completed.reset();plan.reset();
        // Mixed colors, decorations, alignment and zero blank spacing must
        // remain exactly equal even when each paragraph is a separate batch.
        auto styledInput=captureLayout(styled);
        auto styledPlan=buildLayoutGeometry(styledInput,43);
        auto styledReference=buildLayout(styledInput,44);
        RasterAssembly styledAssembly(styledPlan);
        for(int i=0;i<styledPlan->spans.size();++i)styledAssembly.add(rasterizeBlocks(styledPlan,i,1));
        auto styledResult=styledAssembly.finish();
        bool styledEqual=styledResult->rows.size()==styledReference->rows.size()&&styledResult->end==styledReference->end;
        for(qsizetype i=0;i<styledResult->rows.size()&&styledEqual;++i)styledEqual=styledResult->rows[i].raster==styledReference->rows[i].raster&&styledResult->rows[i].y==styledReference->rows[i].y;
        check(styledEqual,"staged mixed decorated text exact reference");
        QTextCursor lc(&large);lc.setPosition(1);lc.insertText(QStringLiteral("가"));
        worker.start(captureLayout(large),12,full.snapshot);auto incremental=waitResult();
        check(incremental.snapshot&&incremental.snapshot->reusedBlocks>=large.blockCount()-2&&incremental.snapshot->parallelBatches==0,"100k incremental paragraph reuse stays serial");
        std::cout<<"METRICS reused_blocks="<<incremental.snapshot->reusedBlocks<<" incremental_ms="<<incremental.milliseconds<<"\n";
        std::cout<<"ENGINE_TESTS_PASS\n";return 0;
    }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
