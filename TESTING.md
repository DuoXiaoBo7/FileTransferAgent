# 测试清单

> 请在**虚拟机或专用测试机**上测试，不建议在主力机安装。测试前记录系统版本、安装包版本与 SHA256。反馈请使用 [测试反馈 Issue 模板](https://github.com/DuoXiaoBo7/FileTransferAgent/issues/new/choose)。

## 1. 环境矩阵

| 场景 | 预期 | 实际 | 结果 |
|---|---|---|---|
| Windows 11 x64 | 正常安装、服务运行 | | |
| Windows 10 x64（22H2 等） | 正常安装、服务运行 | | |
| Windows x86（32 位） | 本构建不适用：安装器 `ArchitecturesAllowed=x64compatible`，应提示不支持 | | |

记录：系统版本（`winver`）、是否管理员、安装包版本与 SHA256、CPU 架构。

## 2. 安装包与安装

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 1 | 用 `SHA256SUMS.txt` 校验 `FileTransferAgentSetup.exe` | SHA256 与发布页一致 | |
| 2 | 右键**以管理员身份运行**安装器 | 仅简体中文页面；无 License 确认页；无目录选择页 | |
| 3 | 查看安装目录 | `C:\Program Files\FileTransferAgent` 下含 `FileTransferAgent.exe`、`LICENSE.txt`、`LICENSE-httplib.txt`、`static\`，无 `.lnk` | |
| 4 | 查看开始菜单 | 出现文件夹「文件传输助手」及快捷方式「文件传输助手」，图标正确 | |
| 5 | 查看桌面 | 出现快捷方式「文件传输助手」，双击可前台启动服务 | |
| 6 | 非管理员运行安装器 | 触发 UAC；拒绝提权则无法继续 | |

## 3. 服务自启与运行状态

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 7 | 管理员终端运行 `"C:\Program Files\FileTransferAgent\FileTransferAgent.exe" -k status` | 返回成功，状态为 `RUNNING` | |
| 8 | 运行 `sc query FileTransferAgent` | `STATE` 为 `4 RUNNING`；`sc qc FileTransferAgent` 的 `START_TYPE` 为 `2 AUTO_START` | |
| 9 | 浏览器访问 `http://127.0.0.1:8888/health` | 返回 200 JSON，含 `"ok":true` 与端口 8888 | |
| 10 | 重启 Windows，登录后再次 `sc query FileTransferAgent` 与访问 `/health` | 服务自动 `RUNNING`，网页可访问 | |

## 4. 桌面路径与上传

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 11 | 查看 `C:\Program Files\FileTransferAgent\logs\FileTransferAgent.log` | 存在 `Desktop root: <当前登录用户桌面>`，不是 `systemprofile\Desktop` | |
| 12 | 另一台局域网设备访问 `http://<本机IP>:8888/`，选「数学」上传一个文件 | 当前登录用户桌面出现 `数学\<文件名>`（如桌面在 D 盘，则位于实际桌面路径） | |
| 13 | 检查 `C:\Windows\System32\config\systemprofile\Desktop` 与 `C:\Windows\SysWOW64\config\systemprofile\Desktop` | 没有被上传的文件 | |
| 14 | 连续上传两个同名文件 | 第二个保存为 `文件名_1.扩展名`，不覆盖 | |
| 15 | 上传 `.txt` / `.docx` / 图片等 | 文件字节完整、可打开；日志记录 `Transfer [科目] '<文件名>'` | |
| 16 | 上传超过 100 MiB 的单文件 | 请求被拒绝（413/400），桌面无残留文件 | |
| 17 | 一次选择 21 个文件 | 被拒绝（超过单次 20 个限制），无残留 | |
| 18 | 切换科目并刷新页面 | 上次科目被 Cookie 记住（如实现），上传文件进入对应科目目录 | |

## 5. 停止 / 重启 / 关机

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 19 | 管理员终端 `-k stop`，再 `-k status` | 状态 `STOPPED`；`sc query` 为 `1 STOPPED`；日志出现 `Server stopped cleanly.` | |
| 20 | `-k start` | 恢复 `RUNNING`，`/health` 200 | |
| 21 | `-k restart` | 先停止再启动，最终 `RUNNING` | |
| 22 | 正常关机并重启 | 服务正常停止，无「服务意外终止」事件；重启后自动 `RUNNING` | |

## 6. 端口绑定失败

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 23 | 在管理员终端前台运行 `FileTransferAgent.exe --port 8888`（服务已占用 8888） | 立即以退出码 `1` 退出，输出/日志为 `Failed to bind on 0.0.0.0:8888`，**不出现** `Listening`，不会误报 `RUNNING`；事件查看器无服务启动成功记录 | |
| 24 | `-k start` 时先用其他程序占用 8888（例如 python -m http.server），观察服务状态 | 服务启动后很快变为 `STOPPED`，`sc query` 不显示 `RUNNING`，日志记录 `Failed to bind` | |
| 25 | 释放占用后 `-k start` | 恢复 `RUNNING` | |

## 7. 卸载与清理

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 26 | 「设置 → 应用」卸载，或管理员运行 `C:\Program Files\FileTransferAgent\unins000.exe` | 卸载前服务被停止并删除；卸载完成后无 UAC 异常 | |
| 27 | `sc query FileTransferAgent` | 返回 1060（服务不存在），无残留 | |
| 28 | 检查 `C:\Program Files\FileTransferAgent` | 安装目录不存在；`logs` 已被清理 | |
| 29 | 检查开始菜单与桌面 | 「文件传输助手」快捷方式已删除 | |
| 30 | 重新安装一遍后再卸载 | 可重复安装/卸载；`-k uninstall` 幂等，不报错 | |

## 8. 日志与事件查看器

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 31 | 打开 `logs\FileTransferAgent.log` | 启动、停止、上传、绑定失败均有时间戳记录 | |
| 32 | 查看「事件查看器 → Windows 日志 → 系统」筛选来源 `Service Control Manager` | 服务安装/启动/停止事件正常；无 7023/7031/7034 异常崩溃 | |
| 33 | 日志文件超过 5 MiB（可手工追加内容模拟）后重启服务 | 轮转为 `FileTransferAgent.old.log`，生成新日志 | |
| 34 | 卸载后检查日志目录 | `logs` 目录随卸载删除 | |

## 9. 快捷方式与前台模式

| # | 步骤 | 预期结果 | 结果 |
|---|---|---|---|
| 35 | 双击桌面「文件传输助手」快捷方式 | 弹出控制台窗口，显示 Static root / Desktop root / Listening；浏览器访问 8888 正常 | |
| 36 | 在控制台按 `Ctrl+C` | 进程退出，日志出现 `Server stopped cleanly.` | |
| 37 | 双击开始菜单快捷方式 | 行为一致，快捷方式均指向 `{app}\FileTransferAgent.exe` | |

## 10. 反馈时请附上

- 系统版本（`winver`）、是否为管理员、安装包版本与 SHA256。
- 失败步骤编号（对应本清单）、复现步骤、预期与实际结果。
- `logs\FileTransferAgent.log` 相关片段、`-k status` 与 `sc query FileTransferAgent` 输出。
- 安装/卸载日志（如 `%TEMP%\Setup Log*.txt`）、事件查看器错误原文。
- 桌面路径实际结果（`Desktop root` 行与你看到的实际落盘路径）。
- 是否在虚拟机/测试机运行。

完整字段见 [测试反馈模板](https://github.com/DuoXiaoBo7/FileTransferAgent/issues/new/choose)。
