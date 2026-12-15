#pragma once
#include <QtGlobal>
#include <functional>
#include <memory>

namespace prompter::output {
enum class PowerEvent { SystemSleep,SystemWake,SessionLock,SessionUnlock,SessionInactive,SessionActive,DisplaySleep,DisplayWake };
// Independent reasons: unlocking cannot clear an outstanding sleep or
// inactive-session condition. Wake never authorizes automatic output.
class PowerState {
public:
    bool observe(PowerEvent event){
        switch(event){
        case PowerEvent::SystemSleep: mask_|=1;return true;
        case PowerEvent::SystemWake: mask_&=~1u;return true;
        case PowerEvent::SessionLock: mask_|=2;return true;
        case PowerEvent::SessionUnlock: mask_&=~2u;return false;
        case PowerEvent::SessionInactive: mask_|=4;return true;
        case PowerEvent::SessionActive: mask_&=~4u;return false;
        case PowerEvent::DisplaySleep: mask_|=8;return true;
        case PowerEvent::DisplayWake: mask_&=~8u;return false;
        }
        return false;
    }
    bool blocked()const{return mask_!=0;}
private:
    unsigned mask_=0;
};
// Owns only this application's native temporary request. No system
// preferences, synthetic input, Away Mode or prevention of explicit sleep.
class PowerLease final {
public:
    PowerLease()=default;
    ~PowerLease();
    PowerLease(const PowerLease&)=delete;
    PowerLease& operator=(const PowerLease&)=delete;
    bool acquire();
    bool release();
    bool active()const{return handle_!=0;}
private:
    quintptr handle_=0;
};
class PowerWatch {
public:
    virtual ~PowerWatch()=default;
};
std::unique_ptr<PowerWatch> createPowerWatch(quintptr windowId,std::function<void(PowerEvent)> callback);
}
