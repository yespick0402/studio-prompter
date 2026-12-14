#pragma once
#include <algorithm>
#include <cmath>
namespace prompter {
class Playback {
public:
    enum class Mode { Paused, Forward, Reverse };
    void setEnd(double value){end_=std::isfinite(value)?std::max(0.0,value):0.0;seek(position_);}
    void seek(double value){if(std::isfinite(value))position_=std::clamp(value,0.0,end_);}
    void setRampSeconds(double v){if(std::isfinite(v))tau_=std::clamp(v,0.0,2.0)/3.0;}
    // Direct input/ordinary controls can slow an existing reverse, but cannot
    // initiate reverse or increase its magnitude. Only protected decrement can.
    void setSpeed(double value){
        if(!std::isfinite(value))return;
        const double lower=std::min(0.0,speed_);
        applySpeed(std::clamp(value,lower,100.0));
    }
    void adjust(double delta){
        if(!std::isfinite(delta))return;
        if(delta<0&&speed_<0)return;
        setSpeed(speed_+delta);
    }
    void protectedDecrease(double amount){
        if(!std::isfinite(amount)||amount<=0)return;
        const double next=std::max(-100.0,speed_-amount);
        if(next<0&&position_<=0){speed_=0;pause();return;}
        applySpeed(next);
    }
    // User pause preserves signed speed. Start/reset/stall safety clears reverse.
    void stopReverse(){if(speed_<0||reverseRecovery_){speed_=0;pause();}}
    void pause(){reverseRecovery_=false;mode_=Mode::Paused;velocity_=0;}
    void toggle(){
        if(mode_!=Mode::Paused){pause();return;}
        if(speed_==0||end_<=0)return;
        if(speed_<0){if(position_<=0){stopReverse();return;}mode_=Mode::Reverse;reverseRecovery_=true;return;}
        if(position_>=end_)position_=0;
        reverseRecovery_=false;mode_=Mode::Forward;
    }
    void reset(){stopReverse();pause();position_=0;}
    void advance(double dt){
        if(!std::isfinite(dt)||dt<=0)return;
        if(dt>.25){++stalls_;stopReverse();pause();return;}
        if(mode_==Mode::Paused)return;
        const double target=speed_*9.0;
        double distance=target*dt;
        if(tau_>0){
            const double decay=std::exp(-dt/tau_);
            distance+=(velocity_-target)*tau_*(-std::expm1(-dt/tau_));
            velocity_=target+(velocity_-target)*decay;
        }else velocity_=target;
        seek(position_+distance);
        if(mode_==Mode::Forward&&position_>=end_)pause();
        if(mode_==Mode::Reverse&&position_<=0){speed_=0;pause();}
    }
    double position()const{return position_;}
    double end()const{return end_;}
    double speed()const{return speed_;}
    double velocity()const{return velocity_;}
    unsigned long long stalls()const{return stalls_;}
    Mode mode()const{return mode_;}
private:
    void applySpeed(double next){
        // Zero must be an actual stop, even when an odd speed crosses the boundary.
        if((speed_<0&&next>0)||(speed_>0&&next<0))next=0;
        const bool wasReverse=mode_==Mode::Reverse||reverseRecovery_;
        const bool pausedNegative=mode_==Mode::Paused&&speed_<0;
        speed_=next;
        if(next==0){mode_=Mode::Paused;velocity_=0;reverseRecovery_=wasReverse;return;}
        if(next<0){if(pausedNegative)return;if(mode_!=Mode::Reverse)velocity_=0;mode_=Mode::Reverse;reverseRecovery_=true;return;}
        if(wasReverse&&end_>0){mode_=Mode::Forward;velocity_=0;}
        reverseRecovery_=false;
    }
    double position_=0,end_=0,speed_=10,velocity_=0,tau_=.1;
    unsigned long long stalls_=0;
    bool reverseRecovery_=false;
    Mode mode_=Mode::Paused;
};
}
