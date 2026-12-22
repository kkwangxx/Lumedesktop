# Lume Windows 构建

## GitHub Actions

工作流位于 [windows.yml](.github/workflows/windows.yml)。推送到 `main` 或在 Actions 页面手动运行 `Windows x64` 即可构建。首次使用 fork 时，如 Actions 页面提示启用工作流，按页面指引开启。

构建会编译 x64 程序和 Dock 的 x86 动画辅助程序，运行 CTest 和管理界面测试。该次运行的 Artifacts 提供可直接运行的 `Lume-1.1.8-windows-x64-setup.exe`。

## 本地构建

需要 Visual Studio 2022 C++ 桌面工具（x86 和 x64）、Windows SDK 10.0.26100（含 C++/WinRT）、CMake 3.25 以上、Ninja、PowerShell、Node.js 26 及 Inno Setup 6.4.2 以上。首次配置需要访问 NuGet，WebView2 SDK 的固定版本及校验值见 [WebView2Sdk.cmake](native-rebuild/cmake/WebView2Sdk.cmake)。

在 **x64 Native Tools Command Prompt for VS 2022** 中从仓库根目录执行以下命令。

```bat
set VSLANG=1033
cmake -S native-rebuild -B build-artifacts/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-artifacts/release --parallel 4
ctest --test-dir build-artifacts/release --output-on-failure
npm --prefix native-rebuild/ui test
```

在 **x86 Native Tools Command Prompt for VS 2022** 中从同一仓库根目录编译辅助程序。

```bat
cmake -S native-rebuild/platform/windows/minimize_animation -B build-artifacts/x86 -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-artifacts/x86 --target LumeMinimizeHost --parallel 4
```

在 PowerShell 中运行打包脚本，按实际位置填写 `ISCC.exe` 路径。

```powershell
.\native-rebuild\packaging\package.ps1 -Build build-artifacts/release -X86 build-artifacts/x86 -Compiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
```

安装程序在 `build-artifacts/packages/`。修改 `ui` 后请重新编译主程序，以同步内置资源校验清单。图标源文件是 `native-rebuild/packaging/lume.svg`，Windows 主程序和安装器使用由它导出的多尺寸 `lume.ico`。
