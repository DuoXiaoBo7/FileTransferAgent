# 参与贡献

欢迎提交测试反馈、缺陷报告、改进建议和 Pull Request。所有形式的建议都通过 GitHub Issues / Pull Requests 公开跟踪，方便其他测试者查阅与复现。

## 提建议 / 报问题

1. 先搜索 [已有 Issues](https://github.com/DuoXiaoBo7/FileTransferAgent/issues)，避免重复。
2. 选择模板新建 Issue：
   - **Bug 报告**：功能异常、卸载残留、服务异常等。
   - **测试反馈**：按 `TESTING.md` 清单在不同 Windows 环境测试后的完整反馈。
   - 其他建议可直接新建空白 Issue，写清使用场景与期望行为。
3. 请脱敏后再粘贴日志（不要把真实内网 IP、个人路径、账号信息发到公开 Issue）。

## 提交代码（Pull Request）

1. Fork 本仓库，基于 `main` 创建分支，例如 `fix/service-uninstall`。
2. 修改后本地构建并自测（步骤见 `BUILDING.md`）：
   ```bat
   cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release --parallel
   ```
   期望零警告；涉及服务/安装器时按 `TESTING.md` 回归相关条目，并重新执行 `ISCC` 打包确认 `installer.iss` 可编译。
3. 只提交源码与必要资源；**不要提交** `build\`、`bin\FileTransferAgent.exe`、`installer\real\`、`installer\FileTransferAgentSetup.exe`、`uploads\`、`.workbuddy\`、日志、证书、私钥或真实配置。
4. 提交信息说明「改了什么、为什么」；涉及界面/服务行为变化时同步更新 README / BUILDING / TESTING 文档。
5. 发起 PR 并填写 PR 模板（改动说明、验证命令与结果、风险与兼容性影响）。CI 非必需，但请在描述中写清你的测试环境（Windows 版本、x64、是否管理员）。
6. 维护者会以评论形式反馈；需要修改时直接在原分支追加提交即可。

## 代码约定

- 标准：ISO C++23，仅依赖标准库与 `src/httplib.h`；不引入 Qt 或其它第三方库。
- 编译选项保持 `-Wall -Wextra` 零警告；Windows 专用代码放在 `#ifdef _WIN32` 中。
- 不改变默认安装目录（`C:\Program Files\FileTransferAgent`）、服务名（`FileTransferAgent`）与默认端口（`8888`），除非 PR 中明确论证兼容性影响。
- 界面文案以简体中文为主；提交与调试输出可使用英文。
- 发布构建为未签名测试版：不要在代码或文档中声称「已签名」「安全」或「生产可用」。

## 许可证

提交贡献即表示你同意以 [MIT License](LICENSE) 授权你的改动，并知悉本项目的测试版免责声明。
