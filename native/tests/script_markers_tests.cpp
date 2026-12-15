#include "script_markers.hpp"
#include "script_txt.hpp"
#include <QCoreApplication>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace prompter::markers;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        const auto text=QStringLiteral("😀 한글 #12 본문 #001\n#12#0 #１２ #abc #\n3 #4끝");
        const auto index=Index::scan(text);
        check(index.entries().size()==5,"legacy ASCII marker grammar and adjacent markers");
        check(index.entries()[0].offset==text.indexOf("#12")&&index.entries()[0].length==3,"UTF16 offset after surrogate pair");
        check(index.first("12")&&index.first("12")->offset==text.indexOf("#12")&&index.count("12")==2,"duplicate first in document order and count");
        check(index.first("001")&&!index.first("1")&&index.first("0")&&index.first("4"),"leading zeros and zero distinct exact IDs");
        check(!index.first("１２")&&!index.first("3")&&!index.first("abc"),"no Unicode digit or cross-line marker");
        bool exact=true;for(const auto &m:index.entries())exact=exact&&text.mid(m.offset,m.length)=="#"+m.number;
        check(exact,"raw document token offsets exact without consuming whitespace");
        check(Index::scan("").entries().isEmpty()&&Index::scan("ordinary # text").entries().isEmpty(),"empty and ordinary text");
        const QString longId(120,u'9');
        check(Index::scan("#"+longId).first(longId)->length==121,"long legacy ID preserved without numeric overflow");
        QString large;while(large.size()<100000)large+=QStringLiteral("한글 #7\n");
        const auto many=Index::scan(large);
        check(many.entries().size()==many.count("7")&&many.count("7")>10000&&many.first("7")->offset==3,"large document duplicate index");
        bool bounded=false;try{Index::scan(QString(prompter::txt::MaxTextUnits+1,u'x'));}catch(const std::runtime_error&){bounded=true;}
        check(bounded,"document bound enforced");
        JumpInput input;
        check(!input.submit(0)&&!input.expire(0)&&input.remaining(0)==0,"idle has no jump");
        check(input.append(u'0',100)&&input.append(u'1',2099)&&input.digits()=="01"&&input.remaining(2099)==2000,"each digit refreshes deadline");
        check(input.remaining(4098)==1&&input.submit(4098)==std::optional<QString>("01")&&input.digits().isEmpty(),"enter before deadline exact number and reset");
        check(input.append(u'8',10)&&input.expire(2010)&&!input.submit(2010),"exact two-second expiry");
        check(input.append(u'4',100)&&input.append(u'5',2100)&&input.digits()=="5","expired prefix never carried into new sequence");
        input.cancel();check(input.digits().isEmpty()&&!input.submit(2101),"escape cancellation");
        check(!input.append(u'１',0)&&!input.append(u'x',0)&&!input.append(u'1',-1),"non-ASCII and invalid clock rejected");
        check(input.append(u'3',100)&&input.expire(99),"backward clock invalidates active input");
        for(int i=0;i<JumpInput::MaxDigits;++i)if(!input.append(u'9',100))throw std::runtime_error("bounded digits");
        check(!input.append(u'9',101)&&!input.submit(101),"overflow cancels entire buffer");
        const auto max=std::numeric_limits<qint64>::max();
        check(input.append(u'2',max-1)&&input.remaining(max)==1999&&input.submit(max)==std::optional<QString>("2"),"monotonic integer limit safe");
        std::cout<<"SCRIPT_MARKERS_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"SCRIPT_MARKERS_FAIL "<<e.what()<<"\n";return 1;}
}
