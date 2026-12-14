#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace prompter {
// GUI-thread-only, fixed-size diagnostics. No script text or identifiers.
class TickTiming {
public:
    using Stages=std::array<double,5>; // playback, layout poll/capture, editor follow, surface request, controls/status
    void observeGap(double ms,bool playing){
        if(!std::isfinite(ms)||ms<=0)return;
        maxGap=std::max(maxGap,ms);
        if(ms>250){
            if(playing)++playingGaps;else ++pausedGaps;
            lastLongGap=ms;lastLongPlaying=playing;lastLongPrevious=previous;
        }
    }
    void observeStages(const Stages &stages){
        previous=stages;double total=0;
        for(size_t i=0;i<stages.size();++i){maxStage[i]=std::max(maxStage[i],stages[i]);total+=stages[i];}
        maxTick=std::max(maxTick,total);
    }
    void observeToolbar(double ms){maxToolbar=std::max(maxToolbar,ms);}
    void observeCapture(double ms){maxCapture=std::max(maxCapture,ms);}
    unsigned long long playingGaps=0,pausedGaps=0;
    bool lastLongPlaying=false;
    double maxGap=0,lastLongGap=0,maxTick=0,maxToolbar=0,maxCapture=0;
    Stages previous{},lastLongPrevious{},maxStage{};
};
}
