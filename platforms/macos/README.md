# CPyMO for macOS

本目录记录经过本地验收的 **0.4.24** macOS 源码。包含四种界面语言、游戏字体设置、Retina 引擎界面与游戏库改进。这是开发分支，不代表已公开发版，其他平台不变。

## 界面语言

从「设置 → 通用」选择跟随系统、简体中文、繁體中文、English 或日本語。启动器即时切换；已经运行的游戏需重开，语言只影响 CPyMO 界面，不改游戏对白或字体。个别 macOS 管理的菜单项可能仍由系统语言决定。日语引擎文案沿用 [CPyMO for NDS 1.4.0](https://github.com/Blueteemo/CPyMO/blob/nds-v1.4.0/cpymo-backends/nds/source/ui-language-extra.h)。

## 在 Mac 上重建

运行要求为 Apple Silicon、macOS 27.0 或更新。27.0.1 已通过实机测试。重建使用 Apple Silicon Mac 和包含 macOS 27.2 SDK 的命令行工具（已验证）；SDK 版本不等于应用的最低运行版本。在本目录运行：

```sh
./build-deps.sh
./build-app.sh
```

依赖脚本下载并核对 SDL2 2.32.10 与 FFmpeg 6.1.3 源码，构建静态依赖；FFmpeg 不启用外部依赖或网络支持。离线可将这两份已下载的档案放进 `build/dependencies/archives/`，按 `dependencies.sha256` 校验后再运行。已有相同版本和配置、最低系统不高于 27.0 的静态依赖可用 `./build-app.sh /absolute/path/to/prefix /absolute/path/to/output`。

默认产物是 `dist/CPyMO.app`，本地临时签名，未公证。脚本会检查签名并跑列表 / 网格选择逻辑测试。安装与导入见 [先读我](USER-GUIDE.txt)。引擎保存路径仍在游戏目录内，验收请用副本。

## 来源与许可

- 游戏库由千岚之夏（Blueteemo）开发，使用 SwiftUI 与 AppKit。
- 引擎基于 [CPyMO Aria 1.1.9](https://github.com/Strrationalism/CPyMO/releases/tag/v1.1.9)。`source/engine/` 是本次 Mac 构建对应的源码，保留 Aria 许可证与第三方头文件内的原始署名。NDS、RG35XX、S60v3 仍使用各自的源目录。
- Mac 应用图标沿用 NDS 桌面转换器图标，字标取自同项目的 RG35XX 开场图；见 [PyMO 图案来源](../../docs/third-party/PYMO-ICON-ATTRIBUTION.md)和 [原 MIT 许可](../../docs/third-party/PYMO-ORIGINAL-MIT-LICENSE.txt)。SDL2、FFmpeg 许可证分别在 `licenses/`。苹方从本机加载，不随源码或产物分发。
- 分支不收录安装包、依赖压缩包、游戏、存档或预览数据。

### macOS 0.4.24

The sidebar wordmark is drawn as vector paths. Settings → General adds Automatic Super Resolution (off by default), applied on the next game launch. The arm64 engine uses system Accelerate to resample eligible background, portrait and in-game UI textures at load time, without sharpening. It preserves logical coordinates, uses bounded caches, and leaves text, video and transition masks unchanged.
