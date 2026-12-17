# CloudMusic.UWP-Repacked

基于 [exp-3 的网易云音乐 UWP 重打包版](https://github.com/exp-3/CloudMusic.UWP-Repacked) 修改，仅支持 **1.4.1 · Windows x64**。

默认服务地址改用 HTTPS，修复了匿名会话覆盖登录状态的问题。原「手机号登录」改为「扫一扫登录」，点击后直接显示二维码，用网易云音乐手机 App 扫码确认即可。微信登录保留。

默认跟随 Windows 的应用颜色模式。打开「设置」→「外观」可随时切换自动、浅色或深色，重启后保留选择。

## 安装

已安装本仓库正式版的用户可直接双击新版 `.appx` 更新，无需卸载或重新导入证书。若下载文件同名，请在安装窗口核对版本号。

1. 在 [最新版本](https://github.com/hrz6976/CloudMusic.UWP-Repacked/releases/latest) 下载 `.cer` 证书和 `.appx` 安装包。
2. 首次安装时，核对发布页的证书指纹，确认信任后右键证书，选择「安装证书」→「本地计算机」→「将所有的证书都放入下列存储」→「浏览」→「受信任人」，完成导入。此步骤需要管理员权限。
3. 双击 `.appx` 安装，从开始菜单打开「网易云音乐」。若提示缺少依赖，请先安装 [上游 x64 依赖包](https://github.com/exp-3/CloudMusic.UWP-Repacked/tree/b87037a537ee59edbc1bb97d12f0e10bc1290ceb/dependencies/x64) 再重试。

本版使用独立签名，首次使用需要重新登录。扫码确认后若播放器没有自动重启，请关闭后重新打开。服务端仍可使登录失效，会员和播放权限以网易云音乐账号为准。

## 从源码构建

安装 Python 3.10+、VS 2022 的 x64 C++ 工具、UWP C++ 库和 Windows SDK。在仓库目录依次运行以下命令。

```powershell
.\compile.cmd
python build.py
```

构建脚本会下载并校验 [上游 1.4.1.0](https://github.com/exp-3/CloudMusic.UWP-Repacked/tree/b87037a537ee59edbc1bb97d12f0e10bc1290ceb)，也可将同名安装包预先放入仓库根目录。生成的文件位于 `work/app`。如需打包，请使用 Windows SDK 的 MakeAppx 和[自己的签名证书](https://learn.microsoft.com/zh-cn/windows/msix/package/create-certificate-package-signing)，并将 `build.py` 中的 `PUBLISHER` 改为证书主题。

会话解析测试随编译运行。另可安装 `unicorn==2.1.4` 后运行 `python test_native.py`，用模拟数据验证原版与修复版的会话处理。

感谢 [exp-3](https://github.com/exp-3/CloudMusic.UWP-Repacked) 的重打包工作。扫码流程参考 [HyPlayer](https://github.com/HyPlayer/HyPlayer)，二维码使用 [Project Nayuki 的 C++ 库](qr/LICENSE.txt) 生成。
