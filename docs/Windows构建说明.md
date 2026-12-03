# Windows 原生重建

需要 Windows x64、Node.js（本次使用 24）、Visual Studio 2022 C++ Build Tools（含 x86 与 x64 MSVC）和 Windows SDK。安装器需要 NSIS 3 Unicode；脚本先查找本机 Tauri 缓存内的 NSIS，再查找 PATH 上的 makensis.exe。

在本目录运行：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

脚本会重建离线二进制索引、品牌图标、x64 与 x86 DLL/启用向导，运行原生核心测试和隔离 TSF 协议测试，再构建 NSIS 安装器、归档源码及生成 SHA-256。

仅构建和测试、不打包：

```powershell
.\scripts\build.ps1 -SkipInstaller
```

复用既有二进制索引时可加 `-SkipData`。源码归档已包含 `data/source/chinese.json`、演示义项和冻结输入集，正常重建不依赖旧项目目录，也不联网。

构建产物在 `build/x64`、`build/x86`；交付在 `release`。MSVC 静态 CRT (`/MT`)，不需要用户安装开发环境。TIP 不含 WebView2。0.1.2 的词库资源为 35,259,845 字节，增加稳定身份和来源；进程内按只读索引查询，不构建整词库 JS 或 C++ 映射表。

所有构建产物都写入当前源码目录。可编辑的词库输入随仓库提供。

TSF 隔离测试不安装或启用输入法，按键订阅用测试代理；真实 Windows manager 提供文档、组合、编辑会话与 UIElement。这些测试不能代替安装器及外部宿主的实际验收。

稳定 GUID 定义于 `native/common.h`；软件版本需同步 `installer/IDMInput.nsi`、两份 `.rc`、`native/app.manifest`、启用向导版本文字及 `scripts/package.mjs`。升级使用新的版本目录，避免覆盖宿主正在加载的 DLL；Alpha 的同版安装只补齐缺失二进制。0.1.1 只改变候选界面，词库二进制和数据协议沿用 0.1.0。

候选界面的离屏预览：

```powershell
.\scripts\preview-candidate.ps1
```

预览复用生产候选绘制代码，读取真实词库，并输出 `记录/候选同行预览-0.1.1.png`。覆盖 100% 和 150% 缩放、英文层、隐藏英文及人为加长释义的省略展示；不安装输入法、不改变系统配置，不代替真实应用验收。

0.1.2 引入数据协议 V2。源码包包括词库工具和 Rime 原型，生产构建仍离线且不需要 Rime SDK。可单独运行 `tools/rime/fetch-sdk.ps1` 和 `tools/rime/run-probe.ps1` 复跑固定版本原型，需联网取得开发 SDK；原型不注册输入法，拒写 ACL 仅施加于 build/rime-m0 下专用夹具并在 finally 恢复。

实际 Windows 安装与宿主兼容性仍需完成[验收与限制](验收与限制.md)中的矩阵。当前安装器尚未签名。
