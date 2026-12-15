#include "output_power.hpp"
#include <utility>
#import <AppKit/AppKit.h>
#import <IOKit/pwr_mgt/IOPMLib.h>

namespace prompter::output {
PowerLease::~PowerLease(){release();}
bool PowerLease::acquire(){
    if(active())return true;
    IOPMAssertionID assertion=kIOPMNullAssertionID;
    // Apple's idle-display assertion also prevents system idle sleep.
    // It does not prevent lid close, explicit sleep or OS security policy.
    const auto result=IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep,
        kIOPMAssertionLevelOn,CFSTR("Studio Prompter active output"),&assertion);
    if(result!=kIOReturnSuccess||assertion==kIOPMNullAssertionID)return false;
    handle_=assertion;return true;
}
bool PowerLease::release(){
    if(!active())return true;
    if(IOPMAssertionRelease(static_cast<IOPMAssertionID>(handle_))!=kIOReturnSuccess)return false;
    handle_=0;return true;
}
namespace {
class Watch final : public PowerWatch {
public:
    explicit Watch(std::function<void(PowerEvent)> callback):center_([NSWorkspace sharedWorkspace].notificationCenter),tokens_([NSMutableArray array]){
        auto add=[&](NSNotificationName name,PowerEvent event){
            const auto invoke=callback;
            id token=[center_ addObserverForName:name object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *){invoke(event);}];
            if(token)[tokens_ addObject:token];
        };
        add(NSWorkspaceWillSleepNotification,PowerEvent::SystemSleep);
        add(NSWorkspaceDidWakeNotification,PowerEvent::SystemWake);
        add(NSWorkspaceSessionDidResignActiveNotification,PowerEvent::SessionInactive);
        add(NSWorkspaceSessionDidBecomeActiveNotification,PowerEvent::SessionActive);
        add(NSWorkspaceScreensDidSleepNotification,PowerEvent::DisplaySleep);
        add(NSWorkspaceScreensDidWakeNotification,PowerEvent::DisplayWake);
    }
    bool ready()const{return tokens_.count==6;}
    ~Watch() override{for(id token in tokens_)[center_ removeObserver:token];}
private:
    NSNotificationCenter *center_;NSMutableArray *tokens_;
};
}
std::unique_ptr<PowerWatch> createPowerWatch(quintptr,std::function<void(PowerEvent)> callback){
    if(!callback)return {};
    auto watch=std::make_unique<Watch>(std::move(callback));if(!watch->ready())return {};
    return watch;
}
}
