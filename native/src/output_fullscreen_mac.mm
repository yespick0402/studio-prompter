#include "output_fullscreen_mac.hpp"
#include <QWindow>
#include <QObject>
#include <utility>
#import <AppKit/AppKit.h>

namespace {
class Observer final : public QObject {
public:
    Observer(QWindow *window,NSView *view,std::function<void(bool,bool)> callback)
        :QObject(window),tokens_([NSMutableArray array]){
        __weak NSView *weakView=view;
        auto add=[&](NSNotificationName name,bool full,bool completed){
            __weak NSView *observedView=weakView;
            const auto invoke=callback;
            id token=[[NSNotificationCenter defaultCenter]
                addObserverForName:name object:nil queue:nil
                usingBlock:^(NSNotification *notification){
                    NSView *current=observedView;
                    if(current && current.window && notification.object==current.window)
                        invoke(full,completed);
                }];
            [tokens_ addObject:token];
        };
        add(NSWindowWillEnterFullScreenNotification,true,false);
        add(NSWindowDidEnterFullScreenNotification,true,true);
        add(NSWindowWillExitFullScreenNotification,false,false);
        add(NSWindowDidExitFullScreenNotification,false,true);
    }
    ~Observer() override{
        for(id token in tokens_) [[NSNotificationCenter defaultCenter] removeObserver:token];
    }
private:
    NSMutableArray *tokens_;
};
}

bool observeMacFullscreen(QWindow *window,std::function<void(bool,bool)> callback){
    if(!window||!callback)return false;
    // Qt Cocoa WId is the NSView pointer. Creating the native view here
    // allows observation before the first (possibly fullscreen) show.
    NSView *view=(__bridge NSView *)reinterpret_cast<void *>(window->winId());
    if(!view)return false;
    new Observer(window,view,std::move(callback));
    return true;
}

bool setMacOutputTopmost(QWindow *window,bool enabled){
    if(!window)return false;
    NSView *view=(__bridge NSView *)reinterpret_cast<void *>(window->winId());
    NSWindow *native=view.window;if(!native)return false;
    const auto target=enabled?NSFloatingWindowLevel:NSNormalWindowLevel;
    if(native.level==target)return true;
    native.level=target;
    return native.level==target;
}
bool macOutputTopmost(QWindow *window){
    if(!window)return false;
    NSView *view=(__bridge NSView *)reinterpret_cast<void *>(window->winId());
    return view.window&&view.window.level==NSFloatingWindowLevel;
}
