#pragma once

#include <windows.h>

namespace lume::platform::windows::notification_area {
bool VisibleTrayWindow(HWND window);
HWND VisibleOverflow();
bool SetOverflowVisibility(HWND tray, bool show);

// Queues activation through Explorer for a tray-hidden WeChat main window.
// Returns once the call is queued. It never changes the window's show state.
bool ActivateWeChat(HWND expectedWindow);
}
