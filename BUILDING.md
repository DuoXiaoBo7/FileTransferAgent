# 构建与打包说明

## 前置要求

| 组件 | 要求 | 说明 |
|---|---|---|
| 系统 | Windows 10/11 x64 | 仅构建 x64 可执行文件 |
| 编译器 | MinGW-w64 GCC 13+（已测试 GCC 13.1.0） | 需 `g++.exe`、`windres.exe`、`mingw32-make.exe` 在 `PATH` 中；可用 Qt 6.8.3 自带的 `Tools\mingw1310_64`，也可用任意 MinGW-w64 发行版 |
| CMake | 3.30+ | 例如 Qt 自带的 `Tools\CMake_64\bin\cmake.exe` |
| Inno Setup | 7（已测试） | 需包含 `Languages\ChineseSimplified.isl` |

项目使用 ISO C++23 标准库与单头文件 `src/httplib.h`，**不链接任何 Qt 库**；Qt 工具链只作为编译器/CMake 来源，用其他 MinGW-w64 同样可以构建。Windows 链接库：`ws2_32 shell32 ole32 wtsapi32 userenv`。

## 1. 编译可执行文件

把 MinGW-w64 的 `bin`（含 `g++.exe`、`windres.exe`、`mingw32-make.exe`）与 CMake 的 `bin` 加入 `PATH`，然后在仓库根目录运行：

```bat
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

产物：`bin\FileTransferAgent.exe`（构建生成物，不在仓库 tree 中；图标与 `1.0.0.0` 版本信息由 `src\app.rc` 提供；图标取自 `src\static\FileTransferAgent.ico`，`CMakeLists.txt` 已把该目录加入 RC 头文件搜索路径）。

- 编译选项 `-Wall -Wextra`，期望零警告。
- 构建产物不嵌入构建机绝对路径。

## 2. 静态资源与运行

- 网页前端源码位于 `src\static\`（`index.html`、`style.css`、`app.js`、`FileTransferAgent.ico`）。
- 运行时静态根目录按以下顺序解析：`<exe目录>\static`（安装后布局）→ `<exe目录>\..\src\static`（源码树开发布局）→ 当前工作目录；也可用 `--static-dir <path>` 显式指定。
- 开发期直接在仓库根运行 `bin\FileTransferAgent.exe --port 8888`（构建后生成），访问 `http://127.0.0.1:8888/`。
- 日志写入 `<静态根目录的上一级>\logs\FileTransferAgent.log`（源码树运行时位于仓库根 `logs\`，已由 `.gitignore` 忽略）；超过 5 MiB 轮转为 `.old.log`。

## 3. 打包安装器

编译出 `bin\FileTransferAgent.exe` 后，直接编译 `src\installer.iss`，**不需要准备任何 `real\` 之类的暂存目录**：

```bat
"<Inno Setup 7 安装目录>\ISCC.exe" src\installer.iss
```

例如 `"D:\Program Files\Inno Setup 7\ISCC.exe" src\installer.iss`。产物：`build\FileTransferAgentSetup.exe`（位于 CMake 构建目录内，已被 `.gitignore` 忽略）。

`src\installer.iss` 直接引用源码树中的文件：

| 来源 | 安装到 | 说明 |
|---|---|---|
| `..\bin\FileTransferAgent.exe` | `{app}\FileTransferAgent.exe` | 编译产物 |
| `static\*` | `{app}\static\` | 网页资源与图标 |
| `..\LICENSE` | `{app}\LICENSE.txt` | MIT 许可证 |
| `..\TESTING_NOTICE.md` | `{app}\TESTING_NOTICE.txt` | 测试声明 |
| `LICENSE-httplib.txt` | `{app}\LICENSE-httplib.txt` | 第三方许可 |

关键固定配置：

- 安装目录 `{commonpf}\FileTransferAgent`（即 `C:\Program Files\FileTransferAgent`）；仅简体中文；仅管理员；无 License 确认页。
- 开始菜单组与桌面快捷方式「文件传输助手」，由安装器创建并指向 `{app}\FileTransferAgent.exe`（安装目录内不放 `.lnk`）。
- 安装后依次执行 `FileTransferAgent.exe -k uninstall / install / start`；卸载时执行 `-k uninstall`，并清理 `{app}\logs`。
- `SetupIconFile` 为 `static\FileTransferAgent.ico`（与程序、站点共用同一图标）；`installer.iss` 为 UTF-8 with BOM。

## 4. 版本号与发布

- 版本号位置：`src\installer.iss` 的 `#define AppVersion "1.0.0"`；`src\app.rc` 的 `FILEVERSION` / `PRODUCTVERSION` / `FileVersion` / `ProductVersion`。本项目不使用 XML 元数据。
- 发布步骤：编译 exe → ISCC 打包 → 计算 `certutil -hashfile build\FileTransferAgentSetup.exe SHA256`（或 `sha256sum`）写入 `SHA256SUMS.txt` → 在 GitHub Releases 新建 tag，上传 `FileTransferAgentSetup.exe` 与 `SHA256SUMS.txt`。
- Release 不在仓库目录树里：它是 GitHub 平台侧的 tag + 附件，见仓库的 Releases 页面。
- 发布包为**未签名测试版**，Release Notes 必须保留该声明，并提醒仅在虚拟机/测试机运行。
- 不要把证书、私钥、内网地址、个人路径、真实部署配置或任何构建/打包产物提交进仓库。

## 5. 常见问题

- **找不到编译器或 `windres`**：确认 MinGW-w64 的 `bin`（`g++.exe`、`windres.exe`、`mingw32-make.exe`）已加入 `PATH`；或使用 `-DCMAKE_CXX_COMPILER=...`、`-DCMAKE_RC_COMPILER=...` 显式指定。
- **windres 找不到图标**：确认 `CMakeLists.txt` 中 `target_include_directories(... src/static)` 生效，且 `src\static\FileTransferAgent.ico` 存在。
- **ISCC 找不到 exe 或图标**：先完成第 1 步编译（需要 `bin\FileTransferAgent.exe`）；确认在仓库根执行 `src\installer.iss`，且该文件为 UTF-8 BOM。
- **页面 404 / 静态资源找不到**：确认 `src\static\` 存在，或运行时用 `--static-dir src\static`。
