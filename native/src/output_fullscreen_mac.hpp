#pragma once
#include <functional>
class QWindow;

// Callback: target fullscreen state, true for actual AppKit completion.
// Observer is owned by the QWindow; no private Qt APIs.
bool observeMacFullscreen(QWindow *window,std::function<void(bool,bool)> callback);
