#pragma once
#include "core/application_settings/application_settings.h"
#include <optional>
#include <string>
#include <string_view>

namespace lume::ui {
enum class ApplicationSettingsAction {
    Snapshot, Language, UiTheme, Autostart,
    ChooseDataDirectory, InterfaceScale, PreviewInterfaceScale, ChooseGame, RemoveGame
};
struct ApplicationSettingsPageCommand {
    ApplicationSettingsAction action = ApplicationSettingsAction::Snapshot;
    std::string language{};
    bool flag = false;
    std::string directory{};
    int scalePercent = 75;
    unsigned gameIndex = 0;
    std::string uiTheme{};
};
std::optional<ApplicationSettingsPageCommand> ParseApplicationSettingsPageJson(
    std::wstring_view json) noexcept;
}
