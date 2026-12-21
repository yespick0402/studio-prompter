#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
namespace prompter {
class Playback {
public:
    enum class Mode { Paused, Forward, Reverse };
    struct ReadingSession {
        double movingSeconds=0,elapsedSeconds=0;
        bool started=false,finished=false,fromStart=false,manual=false,changed=false;
        bool fullRun()const{return finished&&fromStart&&!manual&&!changed;}
    };
    struct Estimate {std::optional<double> total,remaining;bool reverse=false;};
    const ReadingSession &reading()const{return reading_;}
    unsigned long long readingRound()const{return readingRound_;}
    Estimate estimate()const{
        Estimate e;e.reverse=speed_<0;
        if(end_<=0||speed_==0)return e;
        const double rate=std::abs(speed_)*9.0;
        if(speed_>0){e.total=end_/rate;e.remaining=std::max(0.0,end_-position_)/rate;}
        else e.remaining=position_/rate;
        return e;
    }
    void noteManualMove(){if(reading_.started&&!reading_.finished)reading_.manual=true;}
    void noteDocumentChange(){if(reading_.started&&!reading_.finished)reading_.changed=true;}
    void setEnd(double value){
        const double next=std::isfinite(value)?std::max(0.0,value):0.0;
        if(end_>0&&next!=end_)noteDocumentChange();
        end_=next;seek(position_);
    }
    // Internal layout remap is not a user seek.
    void seek(double value){if(std::isfinite(value))position_=std::clamp(value,0.0,end_);}
    void manualSeek(double value){
        if(std::isfinite(value)&&std::clamp(value,0.0,end_)!=position_)noteManualMove();
        seek(value);
    }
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
        if(speed_<0){if(position_<=0){stopReverse();return;}mode_=Mode::Reverse;reverseRecovery_=true;beginReading();return;}
        if(position_>=end_){position_=0;reading_={};}
        reverseRecovery_=false;mode_=Mode::Forward;beginReading();
    }
    void reset(){stopReverse();pause();position_=0;reading_={};}
    // Same movement and safety policy as before. Time is measured using
    // monotonic tick intervals, not frame counts or distance jumps.
    // countMotion=false for slider drag: wall time continues, not reading.
    void advance(double dt,bool countMotion=true){
        if(!std::isfinite(dt)||dt<=0)return;
        const bool session=reading_.started&&!reading_.finished;
        if(dt>.25){
            if(session)reading_.elapsedSeconds+=dt;
            ++stalls_;stopReverse();pause();return;
        }
        if(mode_==Mode::Paused||speed_==0){
            // Zero during active playback is a stationary hold, not a pause:
            // the same reading round continues to accrue wall time only.
            if(session){reading_.elapsedSeconds+=dt;if(mode_!=Mode::Paused&&!countMotion)noteManualMove();}
            return;
        }
        beginReading();
        if(!countMotion)noteManualMove();
        const auto direction=mode_;
        const double target=speed_*9.0,initial=velocity_;
        const auto displacement=[&](double t){
            return target*t+(tau_>0?(initial-target)*tau_*(-std::expm1(-t/tau_)):0.0);
        };
        const double distance=displacement(dt);
        const double before=position_;
        if(tau_>0)velocity_=target+(initial-target)*std::exp(-dt/tau_);else velocity_=target;
        seek(position_+distance);
        const bool forwardEnd=direction==Mode::Forward&&position_>=end_;
        const bool reverseEnd=direction==Mode::Reverse&&position_<=0;
        double moving=dt;
        if(forwardEnd||reverseEnd){
            // Last interval is clipped to the true boundary crossing, using
            // the same eased displacement rather than linear interpolation.
            const double boundary=forwardEnd?end_-before:-before;
            if(boundary==0)moving=0;
            else{
                double lo=0,hi=dt;
                for(int i=0;i<40;++i){
                    const double mid=(lo+hi)*.5;
                    const double d=displacement(mid);
                    if(forwardEnd?d>=boundary:d<=boundary)hi=mid;else lo=mid;
                }
                moving=(lo+hi)*.5;
            }
        }
        if(reading_.started&&!reading_.finished){
            if(countMotion)reading_.movingSeconds+=moving;
            reading_.elapsedSeconds+=forwardEnd?moving:dt;
            if(forwardEnd)reading_.finished=true;
        }
        if(forwardEnd)pause();
        if(reverseEnd){speed_=0;pause();}
    }
    double position()const{return position_;}
    double end()const{return end_;}
    double speed()const{return speed_;}
    double velocity()const{return velocity_;}
    unsigned long long stalls()const{return stalls_;}
    Mode mode()const{return mode_;}
private:
    void beginReading(){
        if(reading_.started&&!reading_.finished)return;
        reading_={};reading_.started=true;++readingRound_;
        reading_.fromStart=mode_==Mode::Forward&&position_==0;
    }
    void applySpeed(double next){
        // Zero must be an actual stop, even when an odd speed crosses the boundary.
        if((speed_<0&&next>0)||(speed_>0&&next<0))next=0;
        const bool wasReverse=mode_==Mode::Reverse;
        const bool pausedNegative=mode_==Mode::Paused&&speed_<0;
        speed_=next;
        // Leave active direction/mode intact at zero and clear momentum now.
        // Explicit pause clears the active state, including reverse recovery.
        if(next==0){velocity_=0;reverseRecovery_=wasReverse;return;}
        if(next<0){if(pausedNegative)return;if(mode_!=Mode::Reverse)velocity_=0;mode_=Mode::Reverse;reverseRecovery_=true;beginReading();return;}
        if(wasReverse&&end_>0){mode_=Mode::Forward;velocity_=0;beginReading();}
        reverseRecovery_=false;
    }
    double position_=0,end_=0,speed_=10,velocity_=0,tau_=.1;
    unsigned long long stalls_=0;
    ReadingSession reading_;
    unsigned long long readingRound_=0;
    bool reverseRecovery_=false;
    Mode mode_=Mode::Paused;
};
}
