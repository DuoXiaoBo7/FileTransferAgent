# 测试声明 / Testing Notice

**测试版，未签名，仅限测试机。这一版仅用于测试和评估，不保证安全。**

- 本项目及其发布包**未经代码签名**（没有证书、没有签名），Windows 可能提示未知发布者或触发 SmartScreen。
- 本项目**未经安全审计**，不保证安全性、可用性、稳定性或数据完整性，请勿用于生产环境或存放重要数据的机器。
- 请只在**虚拟机或专用测试机**上安装运行，不要装在主力工作机。
- 安装与卸载需要管理员权限；Windows 服务 `FileTransferAgent` 默认以 **`LocalSystem`（高权限）** 运行，请知悉该风险，使用前自行审查源码。
- HTTP 服务无认证、无加密，默认监听 `0.0.0.0:8888`，仅适合可信局域网使用；**不要把端口暴露到公网**。
- 本声明不改变 [LICENSE](LICENSE)（MIT License）的授权条款，仅对用途与风险作出提示。

## English summary

This project and its binary releases are provided for **testing and evaluation only**. They are **unsigned**, **not security-audited**, and come with **no guarantee of safety, fitness, or data integrity**. Run them only on virtual machines or dedicated test machines. The Windows service runs as `LocalSystem` (high privilege) by default. The HTTP server has no authentication or TLS and must not be exposed to the public internet. This notice does not modify the MIT License in [LICENSE](LICENSE).
