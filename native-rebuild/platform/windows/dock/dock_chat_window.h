#pragma once

#include "platform/windows/dock/dock_wechat.h"
#include <windows.h>

namespace lume::platform::windows::dock_chat {
enum class ChatWindow { None, WeChat, QQ };
inline ChatWindow ChatMainWindow(HWND window, std::wstring_view className) {
    // WeChat hides its conversation window in the tray; older QQ uses an
    // owned tool window for its main panel. Match their main windows precisely.
    constexpr std::wstring_view qtSuffix = L"QWindowIcon";
    const bool wechat = className == L"WeChatMainWndForPC" ||
        (className.find(L"Qt") == 0 && className.size() > qtSuffix.size() &&
         className.substr(className.size() - qtSuffix.size()) == qtSuffix);
    const bool qq = className == L"TXGuiFoundation" || className == L"Chrome_WidgetWin_1";
    if (!wechat && !qq) return ChatWindow::None;
    if (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_NOACTIVATE) return ChatWindow::None;
    wchar_t title[32]{};
    GetWindowTextW(window, title, ARRAYSIZE(title));
    const std::wstring_view text(title);
    if (wechat && (text == L"微信" || text == L"Weixin" || text == L"WeChat")) return ChatWindow::WeChat;
    if (qq && text == L"QQ") return ChatWindow::QQ;
    return ChatWindow::None;
}
inline bool ChatMainProcess(ChatWindow chat, std::wstring_view executable) {
    if (chat == ChatWindow::WeChat) return dock_wechat::IsExecutable(executable);
    const auto separator = executable.find_last_of(L"\\/");
    if (separator != executable.npos) executable.remove_prefix(separator + 1);
    return chat == ChatWindow::QQ && executable.size() == 6 && _wcsnicmp(executable.data(), L"QQ.exe", 6) == 0;
}
inline bool WeChatConversationWindow(HWND window) {
    // Qt uses the same title and class for small auxiliary surfaces. Compare
    // the normal placement because minimized windows have an icon-size rect.
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(window, &placement)) return false;
    const auto& bounds = placement.rcNormalPosition;
    return bounds.right - bounds.left >= 300 && bounds.bottom - bounds.top >= 240;
}
}
