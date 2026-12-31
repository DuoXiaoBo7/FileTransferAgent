# 文件传输助手 (FileTransferAgent)

一个 Windows 本地 HTTP 文件传输服务：在浏览器里按科目选择文件，拖拽上传后自动保存到**当前登录用户桌面**的对应科目文件夹。单可执行文件、零 Qt 依赖（ISO C++23 + cpp-httplib），支持以 Windows 服务方式开机自启。

> [!WARNING]
> **测试版，未签名，仅限测试机。**
> - 没有代码签名证书：Windows 可能弹出 SmartScreen 或未知发布者警告。
> - 未经安全审计，不保证安全性、可用性与数据完整性。
> - 请只在**虚拟机或专用测试机**上安装运行，不要装在主力工作机。
> - 服务默认以 `LocalSystem`（高权限）运行，安装/卸载需要管理员权限。使用前请自行审查源码。
> - HTTP 无认证、无 TLS，只适合可信局域网；不要暴露到公网。

## 功能

- 浏览器上传：拖拽或多选文件，按 9 个科目（语文 / 数学 / 英语 / 物理 / 化学 / 政治 / 历史 / 地理 / 生物）归档到 `桌面\<科目>\`。
- 面向服务场景：以 Windows 服务运行时，定位**当前交互登录用户**的桌面（`WTSQueryUserToken`），不会写进 `systemprofile\Desktop`。
- 服务管理仿 XAMPP httpd 的 `-k` 风格：`install / uninstall / start / stop / restart / status`。
- 自动启动、卸载时先停止再注销服务，并清理 `logs` 目录。
- 端口独占绑定：端口被占用时直接失败退出，不会误报 `RUNNING`。
- 文件日志：`<安装目录>\logs\FileTransferAgent.log`（超过 5 MiB 轮转为 `.old.log`）。
- 上传限制：单文件 100 MiB、单次请求 512 MiB、单次最多 20 个文件；文件名净化、重名自动追加 `_1` 后缀。

## 下载与安装

安装包发布在 GitHub Releases：<https://github.com/DuoXiaoBo7/FileTransferAgent/releases/latest>

1. 下载 `FileTransferAgentSetup.exe`，并用发布页的 `SHA256SUMS.txt` 校验。
2. 右键**以管理员身份运行**安装器。安装器为简体中文、仅管理员可装、无 License 确认页。
3. 静默安装到 `C:\Program Files\FileTransferAgent`，创建开始菜单组「文件传输助手」和桌面快捷方式「文件传输助手」。
4. 安装后自动注册并启动服务 `FileTransferAgent`（自动启动，`LocalSystem`）。

## 使用

- 浏览器访问：`http://<本机IP>:8888/`（默认监听 `0.0.0.0:8888`）。
- 选择科目、拖入文件、点「开始传输」；成功后桌面对应科目目录出现文件。
- `/health` 返回 JSON 状态，`/api/files` 返回已上传文件列表，`POST /api/upload` 为上传接口（multipart：`file` + `subject`）。
- 文件落在当前登录用户的桌面，例如 `C:\Users\<用户>\Desktop\数学\`；日志中的 `Desktop root` 一行可用于核对实际解析结果。

## 服务管理

```bat
"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k status
"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k stop
"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k start
"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k restart
"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k uninstall
```

- 直接双击桌面快捷方式或 exe 是前台运行（控制台），按 `Ctrl+C` 停止；`-k` 子命令仅在管理员终端可用。
- 卸载：在「设置 → 应用」卸载，或在管理员终端运行安装目录下的 `unins000.exe`；卸载会自动 `-k uninstall` 停止并删除服务，再移除程序和日志。

### 命令行参数

| 参数 | 说明 |
|---|---|
| `--host <addr>` | 监听地址，默认 `0.0.0.0` |
| `--port <1-65535>` | 监听端口，默认 `8888` |
| `--static-dir <path>` | 静态网页根目录（默认 `<exe目录>\static`，兼容开发期 `bin\static`） |
| `--desktop-dir <path>` | 覆盖桌面目录（仅测试用） |
| `--help` / `-h` | 显示帮助 |
| `-k <cmd>` | 服务管理：`install`、`uninstall`、`start`、`stop`、`restart`、`status` |

## 日志

- 服务/前台运行日志：`C:\Program Files\FileTransferAgent\logs\FileTransferAgent.log`。
- 启动时记录版本、静态根目录、解析到的 `Desktop root`、监听地址；停止时记录 `Server stopped cleanly.`；端口绑定失败记录 `Failed to bind on ...`。
- 卸载时安装器会删除 `logs` 目录。

## 目录结构

```text
FileTransferAgent\
├─ src\
│  ├─ main.cpp              HTTP 服务、上传、桌面定位、Windows 服务、-k 命令、日志
│  ├─ httplib.h             cpp-httplib v0.73.0（单头文件）
│  ├─ LICENSE-httplib.txt   cpp-httplib MIT 声明
│  └─ app.rc                图标与版本信息
├─ bin\static\              网页前端（index.html / style.css / app.js / 图标）
├─ installer\
│  ├─ installer.iss         Inno Setup 脚本
│  ├─ FileTransferAgent.ico 安装器与程序图标
│  ├─ LICENSE.txt           随安装包分发
│  └─ real\                 打包暂存目录（构建时生成，不入库）
├─ CMakeLists.txt
├─ qt-toolchain.cmake
├─ build.bat
├─ LICENSE                  项目许可证（MIT）
├─ TESTING_NOTICE.md        测试版声明（未签名、仅限测试机、不保证安全）
├─ BUILDING.md              构建与打包说明
├─ TESTING.md               测试清单
├─ SECURITY.md              安全说明
└─ CONTRIBUTING.md          如何提建议与提交改动
```

## 从源码构建

见 [BUILDING.md](BUILDING.md)。简要步骤：`build.bat` 生成 `bin\FileTransferAgent.exe`，按说明组装 `installer\real\`，用 Inno Setup 7 编译 `installer\installer.iss`。

## 测试与反馈

- 测试清单见 [TESTING.md](TESTING.md)，覆盖 Windows 10/11、x64/x86、安装卸载、服务自启、重启自启、桌面路径、端口冲突、关机/停止、日志与残留清理。
- 测试反馈：<https://github.com/DuoXiaoBo7/FileTransferAgent/issues/new/choose>（选择「测试反馈」模板）。
- 缺陷报告：Issues 选择「Bug 报告」模板；改进建议：新建 Issue 或直接提 Pull Request，流程见 [CONTRIBUTING.md](CONTRIBUTING.md)。
- 安全问题请先看 [SECURITY.md](SECURITY.md)。

## 许可与安全

- 项目代码：MIT License，见 [LICENSE](LICENSE)；发布包内同样附带 `LICENSE.txt`、`TESTING_NOTICE.txt` 与 `LICENSE-httplib.txt`。
- **仅供测试 / 不保证安全**：未审计、未签名；请在虚拟机或专用测试机运行，详见 [TESTING_NOTICE.md](TESTING_NOTICE.md) 与 [SECURITY.md](SECURITY.md)。
- 本仓库与发布包不包含证书、私钥、内网地址或真实部署配置。
