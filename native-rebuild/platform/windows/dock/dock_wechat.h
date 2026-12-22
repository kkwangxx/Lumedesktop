#pragma once

#include <cwchar>
#include <string_view>

namespace lume::platform::windows::dock_wechat {
inline bool IsExecutable(std::wstring_view image) {
    const auto separator = image.find_last_of(L"\\/");
    if (separator != image.npos) image.remove_prefix(separator + 1);
    for (const std::wstring_view executable : {L"Weixin.exe", L"WeChat.exe"})
        if (image.size() == executable.size() && _wcsnicmp(image.data(), executable.data(), image.size()) == 0)
            return true;
    return false;
}
}
