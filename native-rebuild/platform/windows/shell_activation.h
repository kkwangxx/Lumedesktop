#pragma once
#include <windows.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lume::platform::windows {
enum class ShellLaunchKind { Interactive, TrayOnly, Invalid };
struct ShellLaunch {
    ShellLaunchKind kind = ShellLaunchKind::Invalid;
};
ShellLaunch ParseShellLaunch(const std::vector<std::wstring>& arguments);
ShellLaunch CurrentShellLaunch();
}
