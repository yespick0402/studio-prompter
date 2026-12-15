#include "output_power.hpp"
#include <QCoreApplication>
#include <QAbstractNativeEventFilter>
#include <QByteArray>
#include <qt_windows.h>
#include <wtsapi32.h>
#include <cstring>
#include <utility>

namespace prompter::output {
PowerLease::~PowerLease(){release();}
bool PowerLease::acquire(){
    if(active())return true;
    REASON_CONTEXT reason{};reason.Version=POWER_REQUEST_CONTEXT_VERSION;
    reason.Flags=POWER_REQUEST_CONTEXT_SIMPLE_STRING;
    wchar_t label[]=L"Studio Prompter active output";
    reason.Reason.SimpleReasonString=label;
    const HANDLE handle=PowerCreateRequest(&reason);
    if(handle==INVALID_HANDLE_VALUE||!handle)return false;
    const bool system=PowerSetRequest(handle,PowerRequestSystemRequired)!=FALSE;
    const bool display=system&&PowerSetRequest(handle,PowerRequestDisplayRequired)!=FALSE;
    if(!display){
        if(system)PowerClearRequest(handle,PowerRequestSystemRequired);
        CloseHandle(handle);return false;
    }
    handle_=reinterpret_cast<quintptr>(handle);return true;
}
bool PowerLease::release(){
    if(!active())return true;
    const auto handle=reinterpret_cast<HANDLE>(handle_);
    PowerClearRequest(handle,PowerRequestDisplayRequired);
    PowerClearRequest(handle,PowerRequestSystemRequired);
    if(!CloseHandle(handle))return false;
    handle_=0;return true;
}
namespace {
// GUID_SESSION_DISPLAY_STATUS from Microsoft Power Setting GUIDs, scoped to
// the interactive user session (not the whole console or other users).
constexpr GUID sessionDisplay{0x2b84c20e,0xad23,0x4ddf,{0x93,0xdb,0x05,0xff,0xbd,0x7e,0xfc,0xa5}};
class Watch final : public PowerWatch,public QAbstractNativeEventFilter {
public:
    Watch(HWND window,std::function<void(PowerEvent)> callback):window_(window),callback_(std::move(callback)){}
    bool initialize(){
        if(!window_||!callback_)return false;
        session_=WTSRegisterSessionNotification(window_,NOTIFY_FOR_THIS_SESSION)!=FALSE;
        if(!session_)return false;
        display_=RegisterPowerSettingNotification(window_,&sessionDisplay,DEVICE_NOTIFY_WINDOW_HANDLE);
        if(!display_)return false;
        QCoreApplication::instance()->installNativeEventFilter(this);installed_=true;return true;
    }
    ~Watch() override{
        if(installed_&&QCoreApplication::instance())QCoreApplication::instance()->removeNativeEventFilter(this);
        if(display_)UnregisterPowerSettingNotification(display_);
        if(session_)WTSUnRegisterSessionNotification(window_);
    }
    bool nativeEventFilter(const QByteArray &type,void *message,qintptr *)override{
        if(type!="windows_generic_MSG"||!message)return false;
        const auto *msg=static_cast<const MSG*>(message);
        if(msg->hwnd!=window_)return false;
        if(msg->message==WM_WTSSESSION_CHANGE){
            switch(msg->wParam){
            case WTS_SESSION_LOCK:callback_(PowerEvent::SessionLock);break;
            case WTS_SESSION_UNLOCK:callback_(PowerEvent::SessionUnlock);break;
            case WTS_CONSOLE_DISCONNECT:case WTS_REMOTE_DISCONNECT:case WTS_SESSION_LOGOFF:callback_(PowerEvent::SessionInactive);break;
            case WTS_CONSOLE_CONNECT:case WTS_REMOTE_CONNECT:case WTS_SESSION_LOGON:callback_(PowerEvent::SessionActive);break;
            default:break;
            }
        }else if(msg->message==WM_POWERBROADCAST){
            switch(msg->wParam){
            case PBT_APMSUSPEND:callback_(PowerEvent::SystemSleep);break;
            case PBT_APMRESUMEAUTOMATIC:callback_(PowerEvent::SystemWake);break;
            case PBT_POWERSETTINGCHANGE:{
                const auto *setting=reinterpret_cast<const POWERBROADCAST_SETTING*>(msg->lParam);
                if(setting&&IsEqualGUID(setting->PowerSetting,sessionDisplay)&&setting->DataLength==sizeof(DWORD)){
                    DWORD state=0;std::memcpy(&state,setting->Data,sizeof(state));
                    if(state==0)callback_(PowerEvent::DisplaySleep);
                    else if(state==1||state==2)callback_(PowerEvent::DisplayWake);
                }break;
            }
            default:break;
            }
        }
        // Do not suppress the OS message or veto user-initiated suspension.
        return false;
    }
private:
    HWND window_=nullptr;std::function<void(PowerEvent)> callback_;
    HPOWERNOTIFY display_=nullptr;bool session_=false,installed_=false;
};
}
std::unique_ptr<PowerWatch> createPowerWatch(quintptr windowId,std::function<void(PowerEvent)> callback){
    auto watch=std::make_unique<Watch>(reinterpret_cast<HWND>(windowId),std::move(callback));
    if(!watch->initialize())return {};
    return watch;
}
}
