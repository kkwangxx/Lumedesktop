#pragma once

#include <windows.h>
#include <filesystem>
#include <string>
#include <string_view>

namespace lume::platform::windows::minimize_detail {
inline constexpr wchar_t PayloadDirectory[] = L"minimize-animation";
inline constexpr wchar_t PayloadManifest[] = L"minimize-animation.ini";
inline constexpr std::size_t PayloadGenerationLength = 24;

inline bool IsPayloadGeneration(std::wstring_view value) {
    return value.size() == PayloadGenerationLength && value.find_first_not_of(L"0123456789abcdef") == value.npos;
}

inline std::filesystem::path ModuleDirectory() {
    std::wstring path(32768, L'\0');
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!count || count >= path.size()) return {};
    path.resize(count);
    return std::filesystem::path(path).parent_path();
}

inline std::filesystem::path InstalledPayloadDirectory(const std::filesystem::path& root) {
    if (root.empty()) return {};
    const auto manifest = root / PayloadManifest;
    const DWORD attributes = GetFileAttributesW(manifest.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        // Unpackaged builds have their companions next to the main executable.
        return GetLastError() == ERROR_FILE_NOT_FOUND ? root : std::filesystem::path{};
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) return {};
    wchar_t generation[PayloadGenerationLength + 2]{};
    const auto length = GetPrivateProfileStringW(L"payload", L"generation", L"", generation,
                                                 ARRAYSIZE(generation), manifest.c_str());
    const std::wstring_view value(generation, length);
    if (!IsPayloadGeneration(value)) return {};
    return root / PayloadDirectory / std::wstring(value);
}

inline std::filesystem::path HostPath(const std::filesystem::path& directory, unsigned bits) {
    return directory / (L"LumeMinimizeHost" + std::to_wstring(bits) + L".exe");
}

inline std::filesystem::path HookPath(const std::filesystem::path& directory, unsigned bits) {
    auto filename = L"LumeMinimizeHook" + std::to_wstring(bits);
    const auto generation = directory.filename().wstring();
    if (IsPayloadGeneration(generation) && directory.parent_path().filename() == PayloadDirectory)
        filename += L"-" + generation;
    return directory / (filename + L".dll");
}
}  // namespace lume::platform::windows::minimize_detail
