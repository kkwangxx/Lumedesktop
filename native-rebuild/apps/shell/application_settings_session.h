#pragma once
#include "core/application_settings/application_settings.h"
#include "core/ui/application_settings_page_protocol.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace lume::shell {
struct ApplicationSettingsTestPorts {
    std::shared_ptr<application_settings::IPreferencesFile> preferencesFile;
    std::shared_ptr<application_settings::IStartupRegistration> startup;
    std::wstring executablePath;
    std::function<std::string(const std::string&)> chooseDataDirectory;
};
struct ApplicationSettingsOptions {
    std::string preferencesPath;
    bool verification = false;
    ApplicationSettingsTestPorts testPorts;
    // Display-only data folder; the shell resolves it so this session carries no
    // platform dependency. Empty in tests.
    std::string dataDirectory;
    // The worker returns an error code or writes the confirmed next-launch
    // directory to the output parameter. An empty output cancels a prior move.
    std::function<std::string(const std::string&, std::string&)> setDataDirectory;
    std::string pendingDataDirectory;
    std::string dataDirectoryError;
};
class ApplicationSettingsSession final {
public:
    using Notify = std::function<void(const std::wstring&)>;
    // Construct, issue commands, and destroy on the UI thread.
    // Construction only reads preferences; runtime policy changes run on our worker.
    ApplicationSettingsSession(HINSTANCE, ApplicationSettingsOptions, Notify);
    ~ApplicationSettingsSession();
    ApplicationSettingsSession(const ApplicationSettingsSession&) = delete;
    ApplicationSettingsSession& operator=(const ApplicationSettingsSession&) = delete;
    // UI-thread commands; Restore reports queue acceptance, not runtime completion.
    bool Restore();
    std::optional<std::wstring> HandlePage(const ui::ApplicationSettingsPageCommand&, HWND = nullptr);
    std::wstring State() const;
    // Restore 前返回配置意图（新用户默认开启），异步恢复后自启值来自系统读回。
    application_settings::Preferences Preferences() const;
    // UI thread: cancel, stop/wake the runtime dependency, then JoinShutdown.
    // HasWork stays true until the cancelled worker has actually exited.
    void Shutdown();
    // After Shutdown, finish an accepted preference transaction before stopping
    // its runtime dependency. Startup/update cancellation remains nonblocking.
    void FlushPreferences();
    void JoinShutdown();
    bool HasWork() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
