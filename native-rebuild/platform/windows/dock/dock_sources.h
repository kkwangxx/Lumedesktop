#pragma once
#include "core/dock/dock_model.h"
#include <windows.h>
#include <string>
#include <vector>

namespace lume::platform::windows::dock_sources {
// Case-insensitive path identity and NFKC lowercase search keys.
std::string PathKey(std::string_view);
std::string SearchKey(std::string_view);
bool IsWindowsSettings(const std::string& path);
// Files and folders on the user and public desktops, excluding hidden and
// system entries such as desktop.ini. Paths are normalized UTF-8.
std::vector<std::string> DesktopPaths();
// Visible shortcuts in the user and shared Start menu Programs folders.
std::vector<std::string> InstalledAppPaths();
// The program a shortcut represents, or the path itself for other entries.
std::string ShortcutTarget(const std::string& path);
// Programs with a taskbar-style window or a recognized chat main window,
// excluding windows on other desktops and the current process.
std::vector<dock::RunningApp> RunningApps();
// Activates an existing chat main window or cycles the program's windows.
// A single window already in front is minimized. Returns false only when
// the program has no live window and should be started by the caller.
bool ActivateProgram(const std::string& executable, bool animateActivation = false);
bool CloseProgram(const std::string& executable);
// Taskbar-style windows in first-seen order, each marked minimized or not.
std::vector<dock::ProgramWindow> ProgramWindows();
std::vector<dock::ProgramWindow> ProgramWindowsFor(const std::string& executable);
// Restores and focuses a window; a window already in front is minimized.
bool ActivateWindow(std::uint64_t handle, bool animateActivation = false);
// Selecting a preview always restores/focuses; it never toggles minimization.
bool FocusWindow(std::uint64_t handle);
// True when `path` is the Recycle Bin, or a shortcut to it.
bool IsRecycleBin(const std::string& path);
// Accepts existing, real local targets. Managed Shell shortcuts and drive roots
// are never passed to the Recycle Bin.
bool CanRecycle(const std::string& path);
// Returns each source path that the Shell moved to the Recycle Bin.
std::vector<std::string> Recycle(HWND owner, const std::vector<std::string>& paths);
// Registers the desktop folders for shell change notifications to `window`.
ULONG WatchDesktop(HWND window, UINT message);
void StopWatching(ULONG registration);
}  // namespace lume::platform::windows::dock_sources
