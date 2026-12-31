## 改动说明

<!-- 这个 PR 改了什么、为什么改；关联的 Issue 编号（如 Fixes #12） -->

## 验证

- [ ] CMake 构建通过且零警告（附退出码）
- [ ] 涉及服务/安装器时已重新 ISCC 打包（附退出码）
- [ ] 已按 `TESTING.md` 回归相关条目（列出条目编号与结果）

验证环境：Windows 版本 / x64 / 是否管理员：

## 风险与兼容性

<!-- 是否影响安装路径、服务名、默认端口 8888、卸载清理、桌面定位或静态资源加载 -->

## 提交前检查

- [ ] 未提交构建产物（`build\`、`bin\FileTransferAgent.exe`、`installer\real\`、`installer\FileTransferAgentSetup.exe`）
- [ ] 未包含证书、私钥、内网地址、个人路径或真实配置
- [ ] 已同步更新相关文档（README / BUILDING / TESTING / SECURITY）
- [ ] 同意以 MIT License 授权本次改动
