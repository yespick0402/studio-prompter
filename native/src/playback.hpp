#pragma once
#include <algorithm>
#include <cmath>

namespace prompter {
class Playback {
public:
    enum class Mode { Paused, Forward, ReverseHeld };
    void setEnd(double value) { end_ = std::isfinite(value) ? std::max(0.0,value) : 0.0; seek(position_); }
    void seek(double value) { if(std::isfinite(value)) position_=std::clamp(value,0.0,end_); }
    void setSpeed(double value) {
        if(!std::isfinite(value)) return;
        speed_=std::clamp(value,0.0,100.0);
        if(speed_==0.0 || mode_==Mode::ReverseHeld) pause();
    }
    void adjust(double delta) { setSpeed(speed_+delta); }
    void pause() { if(mode_==Mode::ReverseHeld) speed_=0; mode_=Mode::Paused; }
    void toggle() {
        if(mode_!=Mode::Paused) { pause(); return; }
        if(speed_<=0 || end_<=0) return;
        if(position_>=end_) position_=0;
        mode_=Mode::Forward;
    }
    void beginReverse(double amount) {
        if(!std::isfinite(amount) || amount<=0 || position_<=0 || mode_==Mode::ReverseHeld) return;
        reverseSpeed_=std::clamp(amount,0.1,100.0); mode_=Mode::ReverseHeld;
    }
    void releaseReverse() { if(mode_==Mode::ReverseHeld){speed_=0;mode_=Mode::Paused;} }
    void reset() { pause(); position_=0; }
    // A long event-loop stall is not recovered by a sudden on-air jump.
    void advance(double dt) {
        if(!std::isfinite(dt) || dt<=0) return;
        if(dt>0.25) { pause(); return; }
        const double velocity = mode_==Mode::Forward ? speed_*9.0 : mode_==Mode::ReverseHeld ? -reverseSpeed_*9.0 : 0.0;
        seek(position_+velocity*dt);
        if(mode_==Mode::Forward && position_>=end_) pause();
        if(mode_==Mode::ReverseHeld && position_<=0) releaseReverse();
    }
    double position() const { return position_; }
    double end() const { return end_; }
    double speed() const { return speed_; }
    Mode mode() const { return mode_; }
private:
    double position_=0, end_=0, speed_=10, reverseSpeed_=2;
    Mode mode_=Mode::Paused;
};
}
