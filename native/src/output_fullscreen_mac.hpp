#pragma once
#include <functional>
class QWindow;

// Callback: target fullscreen state, true for actual AppKit completion.
// Observer is owned by the QWindow; no private Qt APIs.
bool observeMacFullscreen(QWindow *window,std::function<void(bool,bool)> callback);

// Window level changes do not recreate the native window or move its Space.
bool setMacOutputTopmost(QWindow *window,bool enabled);
bool macOutputTopmost(QWindow *window);
