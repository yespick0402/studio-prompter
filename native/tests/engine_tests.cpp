#include "document.hpp"
#include "layout.hpp"
#include "playback.hpp"
#include <QGuiApplication>
#include <QTextBlock>
#include <QFont>
#include <QColor>
#include <iostream>
#include <cmath>
#include <stdexcept>
using namespace prompter;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);std::cout<<"PASS "<<what<<"\n";}
static QTextCursor select(QTextDocument &d,int a,int b){QTextCursor c(&d);c.setPosition(a);c.setPosition(b,QTextCursor::KeepAnchor);return c;}
static QTextCharFormat charAt(QTextDocument &d,int i){return select(d,i,i+1).charFormat();}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    try{
        Playback p;p.setEnd(1000);p.toggle();p.advance(.1);check(std::abs(p.position()-9)<.001,"time based playback");
        p.setSpeed(20);p.advance(.1);check(std::abs(p.position()-27)<.001,"speed change preserves position");
        p.adjust(-100);check(p.speed()==0&&p.mode()==Playback::Mode::Paused,"normal speed clamps zero and pauses");
        p.setSpeed(-5);check(p.speed()==0,"negative normal input rejected");
        p.setSpeed(10);check(p.mode()==Playback::Mode::Paused,"positive speed does not auto start");
        p.beginReverse(2);p.advance(.1);check(p.position()<27,"protected reverse moves back");
        p.releaseReverse();check(p.speed()==0&&p.mode()==Playback::Mode::Paused,"reverse release stops");
        p.setSpeed(10);p.toggle();auto before=p.position();p.advance(1);check(p.position()==before&&p.mode()==Playback::Mode::Paused,"stall pauses without jump");
        p.seek(999);p.toggle();p.advance(.1);check(p.position()==1000&&p.mode()==Playback::Mode::Paused,"end clamp");
        QTextDocument d;QFont font;font.setPixelSize(40);d.setDefaultFont(font);d.setPlainText(QStringLiteral("안녕하세요 여러분\n\n두 번째 문장\n\n마지막 문장"));
        QTextCharFormat global;global.setFontLetterSpacingType(QFont::AbsoluteSpacing);global.setFontLetterSpacing(1);
        applyCharacter(d,QTextCursor(&d),global);
        QTextCharFormat partial;partial.setFontLetterSpacingType(QFont::AbsoluteSpacing);partial.setFontLetterSpacing(5);partial.setForeground(QColor(Qt::red));partial.setFontWeight(QFont::Bold);
        applyCharacter(d,select(d,0,2),partial);
        check(charAt(d,0).fontLetterSpacing()==5&&charAt(d,3).fontLetterSpacing()==1,"selected character spacing");
        global.setFontLetterSpacing(2);applyCharacter(d,QTextCursor(&d),global);
        check(charAt(d,0).fontLetterSpacing()==2&&charAt(d,3).fontLetterSpacing()==2&&charAt(d,0).foreground().color()==QColor(Qt::red)&&charAt(d,0).fontWeight()==QFont::Bold,"whole setting overwrites only property");
        auto blank=d.begin().next();auto secondBlank=blank.next().next();
        applyBlankFactor(d,QTextCursor(&d),0.5);applyBlankFactor(d,QTextCursor(&d),0,blank.position());
        check(blankFactor(blank)==0&&blankFactor(secondBlank)==0.5,"individual empty paragraph");
        applyRowFactor(d,select(d,0,2),2);check(rowFactor(d.begin())==2&&rowFactor(blank.next())==DefaultRowFactor,"selected paragraph row factor");
        auto s=buildLayout(d,1);check(s->rows.size()>=5&&s->end>0,"native layout");
        int count=0;for(auto &r:s->rows){if(r.blank)++count;if(r.offset==blank.position())check(r.height==0,"zero-height empty line");}
        check(count==2,"explicit blank rows preserved");
        check(s->step(0,1)>0&&s->positionFor(s->anchorAt(s->step(0,1)))==s->step(0,1),"line navigation uses layout coordinates");
        QTextDocument longLine;longLine.setDefaultFont(font);longLine.setPlainText(QString(500,QChar(0xac00)));auto wrap=buildLayout(longLine,2);check(wrap->rows.size()>1,"automatic wrap creates visual rows");
        check(wrap->rows.front().enter==false&&wrap->rows.back().enter==false,"automatic wrap is not Enter");
        check(s->generation==1&&wrap->generation==2,"snapshot revisions immutable");
        std::cout<<"ENGINE_TESTS_PASS\n";return 0;
    }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
