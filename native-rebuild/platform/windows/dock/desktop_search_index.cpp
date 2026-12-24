#include "platform/windows/dock/desktop_search_index.h"
#include "platform/windows/organizer/organizer_text.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cwctype>
#include <mutex>
#include <thread>
#include <utility>

namespace lume::platform::windows {
namespace {
using Microsoft::WRL::ComPtr;
constexpr std::size_t ResultLimit = 100;
constexpr std::size_t IndexBudget = 256 * 1024 * 1024;
constexpr auto RefreshInterval = std::chrono::minutes(10);

std::vector<dock::Entry> Applications() {
    PIDLIST_ABSOLUTE id = nullptr;
    if (FAILED(SHParseDisplayName(L"shell:AppsFolder", nullptr, &id, 0, nullptr))) return {};
    ComPtr<IShellFolder> folder;
    const auto bound = SHBindToObject(nullptr, id, nullptr, IID_PPV_ARGS(folder.GetAddressOf()));
    CoTaskMemFree(id);
    if (FAILED(bound)) return {};
    ComPtr<IEnumIDList> entries;
    if (FAILED(folder->EnumObjects(nullptr, SHCONTF_NONFOLDERS, entries.GetAddressOf())) || !entries) return {};
    std::vector<dock::Entry> apps;
    for (PITEMID_CHILD entry = nullptr; entries->Next(1, &entry, nullptr) == S_OK;) {
        STRRET label{}, parsing{};
        wchar_t name[512]{}, target[1024]{};
        if (SUCCEEDED(folder->GetDisplayNameOf(entry, SHGDN_NORMAL, &label)) &&
            SUCCEEDED(StrRetToBufW(&label, entry, name, ARRAYSIZE(name))) &&
            SUCCEEDED(folder->GetDisplayNameOf(entry, SHGDN_INFOLDER | SHGDN_FORPARSING, &parsing)) &&
            SUCCEEDED(StrRetToBufW(&parsing, entry, target, ARRAYSIZE(target))) && *name && *target) {
            const std::wstring_view value(target);
            const auto path = value.find(L":\\") == 1 ? std::wstring(value) : L"shell:AppsFolder\\" + std::wstring(value);
            apps.push_back({OrganizerUtf8(path), OrganizerUtf8(name), true});
        }
        CoTaskMemFree(entry);
    }
    std::sort(apps.begin(), apps.end(), [](const auto& left, const auto& right) { return left.name < right.name; });
    return apps;
}

bool Matches(std::wstring_view name, std::wstring_view query) {
    return std::search(name.begin(), name.end(), query.begin(), query.end(), [](wchar_t a, wchar_t b) {
        if (a == b) return true;
        if (a < 128) return std::towlower(a) == static_cast<wint_t>(b);
        return CompareStringOrdinal(&a, 1, &b, 1, TRUE) == CSTR_EQUAL;
    }) != name.end();
}

struct File {
    std::size_t directory;
    std::wstring name;
};
}

struct DesktopSearchIndex::Impl {
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
    std::atomic<bool> stopping{false};
    bool dirty = false, rebuild = false;
    std::string query, publishedQuery;
    Results published;
    std::chrono::steady_clock::time_point lastScan{};
    std::vector<dock::Entry> apps;
    std::vector<std::wstring> directories;
    std::vector<File> files;
    std::size_t bytes = 0;
    bool limited = false;

    bool HasRequest() const {
        std::lock_guard<std::mutex> lock(mutex);
        return dirty || rebuild;
    }
    void Publish(bool indexing) {
        std::string requested;
        {
            std::lock_guard<std::mutex> lock(mutex);
            requested = query;
            dirty = false;
        }
        auto needle = OrganizerWide(requested);
        if (!needle.empty()) CharLowerBuffW(needle.data(), static_cast<DWORD>(needle.size()));
        Results results;
        results.indexing = indexing;
        results.limited = limited;
        for (const auto& app : apps) {
            if (needle.empty() || Matches(OrganizerWide(app.name), needle)) results.entries.push_back(app);
            if (results.entries.size() == ResultLimit) break;
        }
        if (!needle.empty()) {
            for (const auto& file : files) {
                if (stopping || results.entries.size() == ResultLimit) break;
                if (!Matches(file.name, needle)) continue;
                const auto path = OrganizerUtf8(directories[file.directory] + file.name);
                const auto name = OrganizerUtf8(file.name);
                results.entries.push_back({path, name, false});
            }
        }
        std::lock_guard<std::mutex> lock(mutex);
        if (query != requested || stopping) return;
        publishedQuery = std::move(requested);
        results.revision = published.revision + 1;
        published = std::move(results);
    }
    void Scan() {
        directories.clear(); files.clear(); bytes = 0; limited = false;
        apps = Applications();
        Publish(true);
        wchar_t roots[128]{};
        const auto count = GetLogicalDriveStringsW(ARRAYSIZE(roots), roots);
        if (count && count < ARRAYSIZE(roots)) {
            for (const wchar_t* path = roots; *path; path += wcslen(path) + 1)
                if (GetDriveTypeW(path) == DRIVE_FIXED) directories.emplace_back(path);
        }
        auto nextPublish = std::chrono::steady_clock::now();
        // Walk paths with ordinary user access. Never recurse into junctions,
        // volume mounts or symlinked directories, which can duplicate the tree.
        for (std::size_t index = 0; index < directories.size() && !stopping && !limited; ++index) {
            const auto directory = directories[index];
            WIN32_FIND_DATAW data{};
            const auto pattern = L"\\\\?\\" + directory + L"*";
            const HANDLE handle = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, 0);
            if (handle != INVALID_HANDLE_VALUE) {
                struct Find { HANDLE handle; ~Find() { FindClose(handle); } } find{handle};
                do {
                    const std::wstring_view name(data.cFileName);
                    if (name == L"." || name == L"..") continue;
                    if (stopping) return;
                    const bool descend = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
                    bytes += sizeof(File) + (name.size() + 1) * sizeof(wchar_t);
                    if (descend) bytes += sizeof(std::wstring) + (directory.size() + name.size() + 2) * sizeof(wchar_t);
                    if (bytes > IndexBudget) { limited = true; break; }
                    files.push_back({index, std::wstring(name)});
                    if (descend) directories.push_back(directory + std::wstring(name) + L"\\");
                } while (FindNextFileW(handle, &data));
            }
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextPublish && HasRequest()) {
                Publish(true);
                nextPublish = now + std::chrono::milliseconds(200);
            }
        }
        lastScan = std::chrono::steady_clock::now();
        Publish(false);
    }
    void Run() {
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        while (!stopping) {
            bool scan = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock, [this] { return stopping || dirty || rebuild; });
                if (stopping) break;
                scan = std::exchange(rebuild, false) || std::chrono::steady_clock::now() - lastScan >= RefreshInterval;
            }
            try {
                if (scan) Scan();
                else Publish(false);
            } catch (...) {
                limited = true;
                lastScan = std::chrono::steady_clock::now();
                std::lock_guard<std::mutex> lock(mutex);
                dirty = false;
                published.indexing = false;
                published.limited = true;
                ++published.revision;
            }
        }
        if (SUCCEEDED(initialized)) CoUninitialize();
    }
};

DesktopSearchIndex::DesktopSearchIndex() : impl_(std::make_unique<Impl>()) {}
DesktopSearchIndex::~DesktopSearchIndex() { Stop(); }
void DesktopSearchIndex::Request(std::string query, bool rebuild) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->stopping || (!rebuild && query == impl_->query && impl_->worker.joinable())) return;
    impl_->query = std::move(query);
    impl_->dirty = true;
    impl_->rebuild = impl_->rebuild || rebuild;
    if (!impl_->worker.joinable()) {
        try {
            impl_->worker = std::thread([state = impl_.get()] { state->Run(); });
            impl_->published.indexing = true;
        }
        catch (...) { impl_->published.limited = true; return; }
    }
    impl_->wake.notify_one();
}
DesktopSearchIndex::Results DesktopSearchIndex::Read(const std::string& query) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (query == impl_->publishedQuery) return impl_->published;
    return {{}, impl_->published.revision, !impl_->published.limited, impl_->published.limited};
}
unsigned DesktopSearchIndex::Revision() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->published.revision;
}
void DesktopSearchIndex::Stop() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->stopping = true;
    }
    impl_->wake.notify_one();
    if (impl_->worker.joinable()) impl_->worker.join();
}
}
