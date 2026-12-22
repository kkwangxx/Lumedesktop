#include "platform/windows/notification_area.h"
#include "platform/windows/diagnostics/runtime_log.h"
#include <dwmapi.h>
#include <ole2.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cwctype>
#include <memory>
#include <new>
#include <string_view>
#include <vector>

namespace lume::platform::windows::notification_area {
namespace {
template<typename T>
using com_ptr = Microsoft::WRL::ComPtr<T>;
using InvokePattern = com_ptr<IUIAutomationInvokePattern>;

struct AutomationApartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~AutomationApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
    bool Available() const { return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE; }
};

com_ptr<IUIAutomation> CreateAutomation() {
    com_ptr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(automation.ReleaseAndGetAddressOf()))) &&
        FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(automation.ReleaseAndGetAddressOf())))) return nullptr;
    com_ptr<IUIAutomation2> limits;
    if (SUCCEEDED(automation.As(&limits))) {
        limits->put_ConnectionTimeout(500);
        limits->put_TransactionTimeout(700);
    }
    return automation;
}

HWND TaskbarBridge(HWND tray) {
    return FindWindowExW(tray, nullptr, L"Windows.UI.Composition.DesktopWindowContentBridge", nullptr);
}

HWND Win10Chevron() {
    const HWND notify = FindWindowExW(FindWindowW(L"Shell_TrayWnd", nullptr), nullptr, L"TrayNotifyWnd", nullptr);
    const HWND button = notify ? FindWindowExW(notify, nullptr, L"Button", nullptr) : nullptr;
    // IsWindowVisible also tests the parent, which Lume may have hidden.
    return button && (GetWindowLongPtrW(button,GWL_STYLE)&WS_VISIBLE) ? button : nullptr;
}
// Windows 11: the chevron is the leftmost SystemTray.NormalButton and, unlike
// app icons, has no Image child. Language independent.
InvokePattern Win11Chevron(IUIAutomation* automation, HWND tray) {
    // Explorer creates the overflow lazily. Its absence before the first click
    // says nothing about whether the chevron exists.
    // Hidden taskbars expose no descendants through their root UIA provider.
    // Explorer's XAML child still exposes the chevron without revealing the bar.
    const HWND bridge=TaskbarBridge(tray);
    VARIANT name;
    VariantInit(&name);
    name.vt = VT_BSTR;name.bstrVal = SysAllocString(L"SystemTray.NormalButton");
    com_ptr<IUIAutomationCondition> byClass, image;
    automation->CreatePropertyCondition(UIA_ClassNamePropertyId, name, byClass.ReleaseAndGetAddressOf());
    VariantClear(&name);
    VARIANT type;
    VariantInit(&type);
    type.vt = VT_I4;type.lVal = UIA_ImageControlTypeId;
    automation->CreatePropertyCondition(UIA_ControlTypePropertyId, type, image.ReleaseAndGetAddressOf());
    com_ptr<IUIAutomationCacheRequest> cache;
    if(!byClass||!image||FAILED(automation->CreateCacheRequest(cache.ReleaseAndGetAddressOf()))||!cache||FAILED(cache->AddProperty(UIA_BoundingRectanglePropertyId)))return nullptr;
    const auto started=GetTickCount64();
    for(HWND host : {bridge,tray}) {
        if(!host)continue;
        if(GetTickCount64()-started>=700)break;
        com_ptr<IUIAutomationElement> root;
        com_ptr<IUIAutomationElementArray> buttons;
        int count=0;
        if(FAILED(automation->ElementFromHandle(host,root.ReleaseAndGetAddressOf()))||!root||GetTickCount64()-started>=700||
           FAILED(root->FindAllBuildCache(TreeScope_Descendants,byClass.Get(),cache.Get(),buttons.ReleaseAndGetAddressOf()))||!buttons||
           FAILED(buttons->get_Length(&count)))continue;
        std::vector<std::pair<LONG,com_ptr<IUIAutomationElement>>> candidates;
        for(int i=0;i<count;++i){
            com_ptr<IUIAutomationElement> button;
            RECT bounds{};
            if(SUCCEEDED(buttons->GetElement(i,button.ReleaseAndGetAddressOf()))&&button&&SUCCEEDED(button->get_CachedBoundingRectangle(&bounds))&&!IsRectEmpty(&bounds))
                candidates.emplace_back(bounds.left,std::move(button));
        }
        std::stable_sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(const auto& candidate:candidates){
            if(GetTickCount64()-started>=700)break;
            const auto& button=candidate.second;
            com_ptr<IUIAutomationElement> child;
            if(FAILED(button->FindFirst(TreeScope_Descendants,image.Get(),child.ReleaseAndGetAddressOf()))||child)continue;
            InvokePattern invoke;
            if(SUCCEEDED(button->GetCurrentPatternAs(UIA_InvokePatternId,IID_PPV_ARGS(invoke.ReleaseAndGetAddressOf())))&&invoke)return invoke;
        }
    }
    return nullptr;
}

bool SetOverflowVisibility(IUIAutomation* automation, HWND tray, bool show) {
    const auto alreadySet = [show] { return (VisibleOverflow() != nullptr) == show; };
    if (alreadySet()) return true;
    if (const HWND chevron = Win10Chevron())
        return SendMessageTimeoutW(chevron, BM_CLICK, 0, 0, SMTO_ABORTIFHUNG, 500, nullptr) != 0;
    if (!automation) return false;
    const auto invoke = Win11Chevron(automation, tray);
    // The overflow can dismiss itself while UI Automation finds the chevron.
    return alreadySet() || (invoke && SUCCEEDED(invoke->Invoke()));
}

bool WeChatTrayName(BSTR title) {
    std::wstring_view name(title, SysStringLen(title));
    while (!name.empty() && iswspace(name.front())) name.remove_prefix(1);
    while (!name.empty() && iswspace(name.back())) name.remove_suffix(1);
    return name == L"微信" || name == L"Weixin" || name == L"WeChat";
}

InvokePattern FindWeChatTrayIcon(IUIAutomation* automation, HWND host) {
    if (!host) return {};
    wchar_t windowClass[96]{};
    GetClassNameW(host, windowClass, ARRAYSIZE(windowClass));
    const std::wstring_view name(windowClass);
    const bool legacy = name == L"TrayNotifyWnd" || name == L"NotifyIconOverflowWindow";
    com_ptr<IUIAutomationElement> root;
    com_ptr<IUIAutomationCondition> condition;
    VARIANT value{};
    PROPERTYID property = UIA_AutomationIdPropertyId;
    if (legacy) {
        property = UIA_ControlTypePropertyId;
        value.vt = VT_I4;
        value.lVal = UIA_ButtonControlTypeId;
    } else {
        value.vt = VT_BSTR;
        value.bstrVal = SysAllocString(L"NotifyItemIcon");
        if (!value.bstrVal) return {};
    }
    const auto conditionResult = automation->CreatePropertyCondition(property, value, condition.GetAddressOf());
    VariantClear(&value);
    if (FAILED(conditionResult) || !condition || FAILED(automation->ElementFromHandle(host, root.GetAddressOf())) || !root) return {};
    com_ptr<IUIAutomationCacheRequest> cache;
    com_ptr<IUIAutomationElementArray> elements;
    if (FAILED(automation->CreateCacheRequest(cache.GetAddressOf())) || !cache || FAILED(cache->AddProperty(UIA_NamePropertyId)) ||
        FAILED(root->FindAllBuildCache(TreeScope_Descendants, condition.Get(), cache.Get(), elements.GetAddressOf())) || !elements) return {};
    int count = 0;
    if (FAILED(elements->get_Length(&count))) return {};
    InvokePattern match;
    for (int i = 0; i < count; ++i) {
        com_ptr<IUIAutomationElement> element;
        if (FAILED(elements->GetElement(i, element.GetAddressOf())) || !element) continue;
        BSTR title = nullptr;
        const bool expected = SUCCEEDED(element->get_CachedName(&title)) && title && WeChatTrayName(title);
        SysFreeString(title);
        if (!expected) continue;
        InvokePattern invoke;
        if (FAILED(element->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(invoke.GetAddressOf()))) || !invoke) continue;
        // The tray provides only a public accessible label. If there is more
        // than one matching icon, do not send commands to an arbitrary app.
        if (match) return {};
        match = std::move(invoke);
    }
    return match;
}

struct WeChatRequest {
    HWND window;
    DWORD process;
    bool StillHidden() const {
        DWORD current = 0;
        GetWindowThreadProcessId(window, &current);
        return current && current == process && !IsWindowVisible(window);
    }
};

bool OpenWeChatTray(const WeChatRequest& request) {
    if (!request.StillHidden()) return false;
    const HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) return false;
    const AutomationApartment apartment;
    if (!apartment.Available()) return false;
    const auto automation = CreateAutomation();
    if (!automation) return false;
    for (const auto host : {FindWindowExW(tray, nullptr, L"TrayNotifyWnd", nullptr), TaskbarBridge(tray), tray}) {
        if (!request.StillHidden()) return false;
        if (const auto invoke = FindWeChatTrayIcon(automation.Get(), host))
            return request.StillHidden() && SUCCEEDED(invoke->Invoke());
    }
    HWND overflow = VisibleOverflow();
    const bool opened = !overflow;
    if (opened) {
        if (!request.StillHidden() || !SetOverflowVisibility(automation.Get(), tray, true)) return false;
        const auto deadline = GetTickCount64() + 1200;
        while (!(overflow = VisibleOverflow()) && request.StillHidden() && GetTickCount64() < deadline) Sleep(15);
    }
    if (overflow && request.StillHidden()) {
        if (const auto invoke = FindWeChatTrayIcon(automation.Get(), overflow))
            if (request.StillHidden() && SUCCEEDED(invoke->Invoke())) return true;
    }
    if (opened && overflow && VisibleOverflow() == overflow) SetOverflowVisibility(automation.Get(), tray, false);
    return false;
}

std::atomic_bool openingWeChat{false};
DWORD WINAPI ActivateWeChatWorker(void* value) {
    const std::unique_ptr<WeChatRequest> request(static_cast<WeChatRequest*>(value));
    try {
        if (!OpenWeChatTray(*request)) diag::Log("dock-wechat", "notification icon activation unavailable");
    } catch (...) {
        // Win32 worker callbacks must not propagate failures out of the process.
    }
    openingWeChat.store(false);
    return 0;
}
}  // namespace

bool VisibleTrayWindow(HWND window) {
    if (!window || !IsWindowVisible(window) || IsIconic(window)) return false;
    DWORD cloaked=0;
    if (SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked) return false;
    if (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_LAYERED) {
        COLORREF key=0;BYTE alpha=255;DWORD flags=0;
        if (GetLayeredWindowAttributes(window,&key,&alpha,&flags) && (flags&LWA_ALPHA) && !alpha) return false;
    }
    RECT bounds{},intersection{};MONITORINFO monitor{sizeof(monitor)};
    return GetWindowRect(window,&bounds) && GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor) &&
        IntersectRect(&intersection,&bounds,&monitor.rcMonitor) &&
        intersection.right-intersection.left>8 && intersection.bottom-intersection.top>8;
}
HWND VisibleOverflow() {
    for (const auto* name : {L"TopLevelWindowForOverflowXamlIsland",L"NotifyIconOverflowWindow"}) {
        const auto window=FindWindowW(name,nullptr);if(VisibleTrayWindow(window))return window;
    }
    return nullptr;
}
bool SetOverflowVisibility(HWND tray, bool show) {
    if (Win10Chevron()) return SetOverflowVisibility(nullptr, tray, show);
    const AutomationApartment apartment;
    if (!apartment.Available()) return false;
    const auto automation = CreateAutomation();
    return SetOverflowVisibility(automation.Get(), tray, show);
}

bool ActivateWeChat(HWND expectedWindow) {
    DWORD process = 0;
    GetWindowThreadProcessId(expectedWindow, &process);
    if (!process) return false;
    if (openingWeChat.exchange(true)) return true;
    auto* request = new (std::nothrow) WeChatRequest{expectedWindow, process};
    if (request && QueueUserWorkItem(ActivateWeChatWorker, request, WT_EXECUTELONGFUNCTION)) return true;
    delete request;
    openingWeChat.store(false);
    return false;
}
}  // namespace lume::platform::windows::notification_area
