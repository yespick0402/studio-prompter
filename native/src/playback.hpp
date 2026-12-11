#pragma once
#include <algorithm>
#include <cmath>
namespace prompter {
class Playback {
public:
    enum class Mode { Paused, Forward, ReverseHeld };
    void setEnd(double value){end_=std::isfinite(value)?std::max(0.0,value):0.0;seek(position_);}
    void seek(double value){if(std::isfinite(value))position_=std::clamp(value,0.0,end_);}
    void setRampSeconds(double v){if(std::isfinite(v))tau_=std::clamp(v,0.0,2.0)/3.0;}
    void setSpeed(double value){
        if(!std::isfinite(value))return;
        if(mode_==Mode::ReverseHeld){releaseReverse();}
        speed_=std::clamp(value,0.0,100.0);
        if(speed_==0)pause();
    }
    void adjust(double delta){setSpeed(speed_+delta);}
    void pause(){if(mode_==Mode::ReverseHeld)speed_=0;mode_=Mode::Paused;velocity_=0;}
    void toggle(){
        if(mode_!=Mode::Paused){pause();return;}
        if(speed_<=0||end_<=0)return;
        if(position_>=end_)position_=0;
        mode_=Mode::Forward;
    }
    void beginReverse(double amount){
        if(!std::isfinite(amount)||amount<=0||position_<=0||mode_==Mode::ReverseHeld)return;
        reverseSpeed_=std::clamp(amount,.1,100.0);velocity_=0;mode_=Mode::ReverseHeld;
    }
    void releaseReverse(){if(mode_==Mode::ReverseHeld){speed_=0;pause();}}
    void reset(){pause();position_=0;}
    // Exact integral of exponential speed easing, independent of tick partition.
    // Emergency pause, zero speed, reverse release and stalls stop immediately.
    void advance(double dt){
        if(!std::isfinite(dt)||dt<=0)return;
        if(dt>.25){++stalls_;pause();return;}
        if(mode_==Mode::Paused)return;
        const double target=mode_==Mode::Forward?speed_*9.0:-reverseSpeed_*9.0;
        double distance=target*dt;
        if(tau_>0){
            const double decay=std::exp(-dt/tau_);
            distance+=(velocity_-target)*tau_*(-std::expm1(-dt/tau_));
            velocity_=target+(velocity_-target)*decay;
        }else velocity_=target;
        seek(position_+distance);
        if(mode_==Mode::Forward&&position_>=end_)pause();
        if(mode_==Mode::ReverseHeld&&position_<=0)releaseReverse();
    }
    double position()const{return position_;}
    double end()const{return end_;}
    double speed()const{return speed_;}
    double velocity()const{return velocity_;}
    unsigned long long stalls()const{return stalls_;}
    Mode mode()const{return mode_;}
private:
    double position_=0,end_=0,speed_=10,reverseSpeed_=2,velocity_=0,tau_=.1;
    unsigned long long stalls_=0;
    Mode mode_=Mode::Paused;
};
}
