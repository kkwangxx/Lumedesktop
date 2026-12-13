#pragma once
#include <windows.h>
#include <functional>
#include <deque>
#include <optional>
#include <string>
namespace lume::platform::windows {
enum class TrayAction { Open, Exit };
std::optional<TrayAction> MapTrayCommand(UINT command);
class ApplicationTray final {
public:
    bool Create(HINSTANCE instance, std::function<void(TrayAction)> handler,
        std::function<void()> heartbeat = {});
    HWND Window() const { return window_; }
    ~ApplicationTray();
private:
    HWND window_ = nullptr;
    std::function<void(TrayAction)> handler_;
    std::function<void()> heartbeat_;
    bool AddIcon();
    static LRESULT CALLBACK WindowProc(HWND,UINT,WPARAM,LPARAM);
};
}
