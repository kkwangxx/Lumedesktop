# Lume

这是 [kkwangxx/Lumedesktop](https://github.com/kkwangxx/Lumedesktop) 维护的 Windows 桌面精简分支，基于 Lume Desktop 1.1.7。打开主窗口即可管理 Dock、图标收纳和桌面卡片。右上角的齿轮打开设置。

## 下载与运行

在 [GitHub Actions](https://github.com/kkwangxx/Lumedesktop/actions/workflows/windows.yml) 选择一次成功的 Windows x64 构建，下载页面下方的 `Lume-windows-x64` 产物并解压。

- 安装版运行 `Lume-1.1.7-windows-x64-setup.exe`，按当前 Windows 用户安装。
- 免安装版完整解压 `Lume-1.1.7-windows-x64.zip`，运行 `Lume.exe`。请将 `ui` 文件夹和辅助程序与主程序放在一起。

运行环境为 Windows 10 / 11 x64 和 Microsoft Edge WebView2 Runtime。设置默认保存在 `%LOCALAPPDATA%\LumeDesktopFork`。从原版切换时，请先在系统托盘退出原版。

## 使用

**Dock** 支持固定应用、运行窗口预览、启动台、控制中心、系统托盘和多显示器。彩色九宫格按钮打开启动台。

在首页打开 Dock 开关，点击 Dock 卡片，进入「设置 → Dock 栏唤出」，打开「启用唤出」后可选择一种方式。

| 唤出方式 | 操作 |
| --- | --- |
| 滑动唤出 | 默认底部布局下，鼠标向下滑到屏幕底边并停留约 150 毫秒。底部有任务栏时停在任务栏上沿。Dock 移到其他边缘时，触发区域随之移动。 |
| 快捷键唤出 | 默认 `Win + Insert`。点击快捷键框可录制新组合，提示冲突时可重新设置。 |

**图标收纳** 支持文件、文件夹和快捷方式分组，可调整图标大小、间距和材质。双击打开项目。

**桌面卡片** 包括时间、日历、天气、待办清单、黄历、性能、桌面音乐、音频频谱、番茄钟、时光和倒数日。桌面音乐控制 Windows 当前媒体会话。天气卡片需要联网获取数据。

**设置** 包含语言、主题、开机自启动、界面缩放、数据目录和游戏模式。首次运行默认关闭开机自启动。修改数据目录后重启生效。

本分支已移除壁纸管理与播放、账号登录、在线音乐库、灵动岛、独立任务栏美化、轮盘菜单、独立图标隐藏和原版更新服务。

## 项目来源与修改

- 原项目为 [HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop)，本分支的起点为 [1.1.7 源码快照 0f2dad4](https://github.com/kkwangxx/Lumedesktop/commit/0f2dad4)。原始导出记录见 [SOURCE-REVISION.txt](SOURCE-REVISION.txt)。
- 参考 [afawfawffaf/lume-desktop](https://github.com/afawfawffaf/lume-desktop) 的 [收纳图标启动修复](https://github.com/afawfawffaf/lume-desktop/commit/043bfa2)、[材质捕获停滞检测](https://github.com/afawfawffaf/lume-desktop/commit/2a221e0)、[Dock 边缘唤出](https://github.com/afawfawffaf/lume-desktop/commit/7dbf16b) 和 [MSVC 头文件依赖跟踪修复](https://github.com/afawfawffaf/lume-desktop/commit/9c8ade2)。
- 本分支恢复了唤出方式选择，修复重启后滑动模式被覆盖的问题，简化管理界面，并使用维护者提供的蓝紫色 L 图标。构建和打包步骤见 [BUILDING.md](BUILDING.md)。

## 许可

Copyright (C) 2026 Lume 作者。源代码按 [GNU AGPL-3.0](LICENSE) 发布。原项目保留名称、标志和图标的商标权，源码许可不授予这些权利。此仓库为独立维护的修改版。第三方组件与资源见 [THIRD-PARTY.md](THIRD-PARTY.md)。
