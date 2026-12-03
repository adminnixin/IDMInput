# IDM 系统输入法

IDM 是面向 Windows 10/11 x64 的离线中英学习输入法，当前版本为 **0.1.2-alpha**。用户可以用全拼或简拼输入中文，并在候选词旁查看英文释义。少量英文演示义项可通过 Tab 选择，义项尚待人工审校。程序默认不联网、不保存输入历史、不读取剪贴板。

输入服务通过 Windows TSF 加载，提供 x64 和 x86 两种架构。生产版本使用项目自有的拼音引擎。词库源码和构建工具随仓库提供，词库包含 121,412 条中文词音路径。

## 构建和测试

在 Windows 上安装 Node.js、Visual Studio 2022 C++ Build Tools（x64/x86）和 Windows SDK。要生成安装器，还需要 NSIS 3 Unicode。

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -SkipInstaller
```

构建产物在 `build/`，自动测试报告在 `记录/`。去掉 `-SkipInstaller` 可生成 `release/IDMInput-0.1.2-alpha-Setup.exe` 及源码归档。安装后，以普通用户身份打开开始菜单中的 IDM 启用向导，再用 Win+Space 选择输入法。

- [Windows 构建说明](docs/Windows构建说明.md)
- [使用指南](docs/使用指南.md)与[键位规格](规格/键位与状态机.md)
- [验收与限制](docs/验收与限制.md)

当前安装器尚未签名。自动测试覆盖词库、核心和隔离 TSF 编辑会话。记事本、Word、Chrome 等实际宿主的兼容性仍待验收。

## 许可

项目程序源码采用 [MIT](LICENSE.txt)，中文衍生词库采用 [CC BY-SA 4.0](data/CC-BY-SA-4.0.txt)。CC-CEDICT 和 jieba 的来源、署名、改动及许可见[第三方声明](docs/第三方声明.md)。
