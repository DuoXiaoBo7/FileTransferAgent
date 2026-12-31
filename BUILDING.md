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

产物：`bin\FileTransferAgent.exe`（已嵌入图标与 `1.0.0.0` 版本信息，由 `src/app.rc` 提供）。

- 编译选项 `-Wall -Wextra`，期望零警告。
- 构建产物不嵌入构建机绝对路径；运行时的默认静态目录按 `<exe目录>\static` → `<exe目录>\..\bin\static` → 当前工作目录依次解析。
- 开发期可直接运行 `bin\FileTransferAgent.exe --port 8888`（`bin\static` 存在时优先使用），或在仓库根用 `--static-dir bin\static`。

## 2. 组装安装载荷 `installer\real\`

`installer\real\` 是打包暂存目录，**不纳入版本库**（见 `.gitignore`）。从干净检出构建时先创建：

```bat
mkdir installer\real\static
copy /Y bin\FileTransferAgent.exe installer\real\
copy /Y bin\static\* installer\real\static\
copy /Y LICENSE installer\real\LICENSE.txt
copy /Y TESTING_NOTICE.md installer\real\TESTING_NOTICE.txt
copy /Y src\LICENSE-httplib.txt installer\real\
```

`installer\real\` 最终内容：

```text
real\
├─ FileTransferAgent.exe
├─ LICENSE.txt
├─ LICENSE-httplib.txt
├─ TESTING_NOTICE.txt
└─ static\
   ├─ FileTransferAgent.ico
   ├─ app.js
   ├─ index.html
   └─ style.css
```

## 3. 打包安装器

```bat
"<Inno Setup 7 安装目录>\ISCC.exe" installer\installer.iss
```

例如本机为 `"D:\Program Files\Inno Setup 7\ISCC.exe"`。产物：`installer\FileTransferAgentSetup.exe`。

`installer\installer.iss` 的关键固定配置：

- 安装目录 `{commonpf}\FileTransferAgent`（即 `C:\Program Files\FileTransferAgent`）；仅简体中文；仅管理员；无 License 确认页。
- 开始菜单组与桌面快捷方式「文件传输助手」，由安装器创建并指向 `{app}\FileTransferAgent.exe`（安装目录内不放 `.lnk`）。
- 安装后依次执行 `FileTransferAgent.exe -k uninstall / install / start`；卸载时执行 `-k uninstall`，并清理 `{app}\logs`。
- `installer.iss` 为 UTF-8 with BOM，`FileTransferAgent.ico` 为安装器/快捷方式图标。

## 4. 版本号与发布

- 版本号出现位置：`installer\installer.iss` 的 `#define AppVersion "1.0.0"`（生成 `AppVersion`、`VersionInfoVersion`、`VersionInfoProductVersion`）；`src\app.rc` 的 `FILEVERSION`/`PRODUCTVERSION`/`FileVersion`/`ProductVersion`。本项目不使用 XML 元数据。
- 发布步骤：编译 exe → 同步 `installer\real\FileTransferAgent.exe` → ISCC 打包 → 计算 `certutil -hashfile installer\FileTransferAgentSetup.exe SHA256`（或 `sha256sum`）写入 `SHA256SUMS.txt` → 在 GitHub Releases 新建 tag `v1.0.0`，上传 `FileTransferAgentSetup.exe` 与 `SHA256SUMS.txt`。
- Release 不在仓库目录树里：它是 GitHub 平台侧的 tag + 附件，见仓库的 Releases 页面。
- 发布包为**未签名测试版**，Release Notes 必须保留该声明，并提醒仅在虚拟机/测试机运行。
- 不要把证书、私钥、内网地址、个人路径、真实部署配置或 `.workbuddy`、`build`、`uploads`、`installer\real`、本机工具链脚本提交进仓库或打进发布包。

## 5. 常见问题

- **找不到编译器或 `windres`**：确认 MinGW-w64 的 `bin`（`g++.exe`、`windres.exe`、`mingw32-make.exe`）已加入 `PATH`；或使用 `-DCMAKE_CXX_COMPILER=...`、`-DCMAKE_RC_COMPILER=...` 显式指定。
- **ISCC 中文乱码**：确认 `installer.iss` 带 UTF-8 BOM；用 Inno Setup 7 打开并编译。
- **`real\` 目录缺失导致编译失败**：按第 2 步组装载荷后再执行 ISCC。
