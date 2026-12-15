#pragma once
#include <chrono>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <vector>
#include <array>
namespace prompter {
struct FrameStats {double fps=0,p95=0,max=0;int samples=0,late=0;};
// Render-thread frameSwapped callbacks and GUI-thread readers share only this meter.
// Measures presentation callbacks, not physical panel scanout. Idle gaps reset.
class FrameMeter {
public:
    void mark(){
        using Clock=std::chrono::steady_clock;
        const auto now=Clock::now();std::lock_guard<std::mutex> lock(mutex_);
        if(last_!=Clock::time_point{}){
            double ms=std::chrono::duration<double,std::milli>(now-last_).count();
            if(ms>1000){count_=0;next_=0;}
            else if(ms>0){values_[next_]=ms;next_=(next_+1)%values_.size();count_=std::min(count_+1,values_.size());}
        }last_=now;
    }
    // Explicit measurement window; no prior idle/seek interval mixed in.
    void reset(){std::lock_guard<std::mutex> lock(mutex_);last_={};count_=0;next_=0;}
    FrameStats read(double refreshHz=60)const{
        std::lock_guard<std::mutex> lock(mutex_);
        FrameStats s;if(count_==0||std::chrono::steady_clock::now()-last_>std::chrono::seconds(1))return s;
        std::vector<double> v(values_.begin(),values_.begin()+count_);std::sort(v.begin(),v.end());double sum=0;
        const double limit=1500.0/std::max(1.0,refreshHz);
        for(double d:v){sum+=d;if(d>limit)++s.late;}
        s.samples=int(v.size());s.fps=sum>0?1000*v.size()/sum:0;s.p95=v[size_t(std::ceil(v.size()*.95))-1];s.max=v.back();return s;
    }
private:
    mutable std::mutex mutex_;
    std::chrono::steady_clock::time_point last_{};
    std::array<double,240> values_{};
    size_t count_=0,next_=0;
};
}
