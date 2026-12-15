#include "script_markers.hpp"
#include "script_txt.hpp"
#include <stdexcept>

namespace prompter::markers {
namespace {
bool asciiDigit(QChar c){return c>=u'0'&&c<=u'9';}
}
Index Index::scan(const QString &text){
    if(text.size()>txt::MaxTextUnits)throw std::runtime_error("marker document limit");
    Index result;
    const int n=int(text.size());
    for(int i=0;i<n;){
        if(text.at(i)!=u'#'||i+1>=n||!asciiDigit(text.at(i+1))){++i;continue;}
        const int start=i++;
        const int digits=i;
        while(i<n&&asciiDigit(text.at(i)))++i;
        const QString number=text.mid(digits,i-digits);
        if(!result.first_.contains(number))result.first_.insert(number,int(result.entries_.size()));
        ++result.counts_[number];
        result.entries_.append(Marker{number,start,i-start});
    }
    return result;
}
std::optional<Marker> Index::first(const QString &number)const{
    const auto it=first_.constFind(number);
    if(it==first_.cend())return {};
    return entries_.at(it.value());
}
qint64 JumpInput::remaining(qint64 now)const{
    if(digits_.isEmpty()||now<0||now<last_)return 0;
    const auto elapsed=now-last_; // both nonnegative, ordered
    return elapsed>=TimeoutMs?0:TimeoutMs-elapsed;
}
bool JumpInput::expire(qint64 now){
    if(digits_.isEmpty()||remaining(now)>0)return false;
    cancel();return true;
}
bool JumpInput::append(QChar digit,qint64 now){
    expire(now);
    if(now<0||!asciiDigit(digit))return false;
    // Overflow cancels the whole sequence rather than jumping to a
    // silently truncated number. Longer IDs remain list-addressable.
    if(digits_.size()>=MaxDigits){cancel();return false;}
    digits_.append(digit);last_=now;return true;
}
std::optional<QString> JumpInput::submit(qint64 now){
    expire(now);
    if(digits_.isEmpty())return {};
    const auto result=digits_;cancel();return result;
}
}
