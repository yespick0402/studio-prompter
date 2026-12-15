#pragma once
#include <chrono>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <vector>
#include <array>
#include <cstdint>
namespace prompter {
struct FrameStats {double fps=0,p95=0,max=0;int samples=0,late=0;bool refreshKnown=false;double refreshHz=0;};
struct SceneTiming {std::uint64_t generation=0;double request=-1,scene=-1,callback=-1;};
// Per-window diagnostic state only. Scene-node completion and frameSwapped
// are separate observations; neither certifies physical panel scanout.
class FrameMeter {
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    void setContext(bool exposed,bool continuous,double refreshHz){
        std::lock_guard<std::mutex> lock(mutex_);
        const double hz=std::isfinite(refreshHz)&&refreshHz>0?refreshHz:0;
        if(exposed_!=exposed||std::abs(hz-refreshHz_)>.1||((hz==0)!=(refreshHz_==0))||(!continuous_&&continuous))
            clearCadence();
        if(!exposed){timing_={};sceneGeneration_=0;}
        exposed_=exposed;continuous_=continuous&&exposed;refreshHz_=hz;
    }
    void arm(std::uint64_t generation,double requestMs,Time now=Clock::now()){
        std::lock_guard<std::mutex> lock(mutex_);
        timing_={};sceneGeneration_=0;
        if(exposed_&&generation&&requestMs>=0){timing_={generation,requestMs,-1,-1};requestAt_=now;}
    }
    void cancelTiming(){std::lock_guard<std::mutex> lock(mutex_);timing_={};sceneGeneration_=0;}
    void invalidateScene(){
        std::lock_guard<std::mutex> lock(mutex_);
        timing_={};sceneGeneration_=0;clearCadence();
    }
    void scene(std::uint64_t generation,Time now=Clock::now()){
        std::lock_guard<std::mutex> lock(mutex_);
        if(!exposed_)return;
        sceneGeneration_=generation;
        if(generation&&generation==timing_.generation&&timing_.scene<0&&now>=requestAt_)
            timing_.scene=elapsed(now);
    }
    void mark(Time now=Clock::now()){
        std::lock_guard<std::mutex> lock(mutex_);
        if(!exposed_)return;
        if(timing_.generation&&sceneGeneration_==timing_.generation&&timing_.scene>=0&&timing_.callback<0&&now>=requestAt_){
            const double t=elapsed(now);if(t>=timing_.scene)timing_.callback=t;
        }
        if(last_!=Time{}){
            const double ms=std::chrono::duration<double,std::milli>(now-last_).count();
            if(ms>1000&&!continuous_)clearCadence();
            else if(ms>0){values_[next_]=ms;next_=(next_+1)%values_.size();count_=std::min(count_+1,values_.size());}
        }
        last_=now;
    }
    // Cadence reset is independent of revision timing.
    void reset(){std::lock_guard<std::mutex> lock(mutex_);clearCadence();}
    SceneTiming timing(std::uint64_t generation)const{
        std::lock_guard<std::mutex> lock(mutex_);
        return exposed_&&timing_.generation==generation?timing_:SceneTiming{};
    }
    FrameStats read(Time now=Clock::now())const{
        std::lock_guard<std::mutex> lock(mutex_);
        FrameStats s;s.refreshKnown=refreshHz_>0;s.refreshHz=refreshHz_;
        if(!exposed_||count_==0||now-last_>std::chrono::seconds(1))return s;
        std::vector<double> v(values_.begin(),values_.begin()+count_);std::sort(v.begin(),v.end());double sum=0;
        const double limit=s.refreshKnown?1500.0/refreshHz_:0;
        for(double d:v){sum+=d;if(s.refreshKnown&&d>limit)++s.late;}
        s.samples=int(v.size());s.fps=sum>0?1000*v.size()/sum:0;s.p95=v[size_t(std::ceil(v.size()*.95))-1];s.max=v.back();return s;
    }
private:
    double elapsed(Time now)const{return timing_.request+std::chrono::duration<double,std::milli>(now-requestAt_).count();}
    void clearCadence(){last_={};count_=0;next_=0;}
    mutable std::mutex mutex_;
    Time last_{},requestAt_{};
    std::array<double,240> values_{};
    size_t count_=0,next_=0;
    bool exposed_=false,continuous_=false;
    double refreshHz_=0;
    std::uint64_t sceneGeneration_=0;
    SceneTiming timing_{};
};
}
