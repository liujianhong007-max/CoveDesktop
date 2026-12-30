# 泊岸桌面 · Cove Desktop

面向 Windows 11 x64 的桌面工具，包含 Dock、文件收纳、动态壁纸、桌面组件和灵动岛。

[国内下载](https://cnb.cool/menghuangongdian/Covedesktop/-/releases) · [GitHub 下载](https://github.com/liujianhong007-max/CoveDesktop/releases/latest) · [使用说明](COVE.md) · [许可](LICENSE) · [第三方来源](THIRD-PARTY.md)

## 安装和更新

在 Releases 下载 x64 Full Setup EXE。按当前用户安装，首次使用不需要 Lume。请先退出原版或旧的便携版。安装程序没有 Windows 商业代码签名。若电脑没有 WebView2，安装程序将通过微软引导程序联网安装。Token 花园需要在默认目录安装 Node.js 24 和本地用量记录。泊岸精选、已下载壁纸和本地导入可离线使用。在线壁纸依赖第三方远程服务。

从 1.1.7.31 开始，泊岸优先从腾讯 CNB 获取更新清单和安装包，遇到连接或校验失败时自动改用 GitHub。两条线路共用同一签名密钥和安装包哈希。28 和 29 版通过 GitHub 获取首次双线路更新。可在「设置 → 通用」关闭，也可以在「设置 → 关于」手动检查。点击下载并安装后，客户端校验大小与 SHA-256，安装程序退出当前目录的泊岸并原位更新，自动重启到托盘。更新会重启泊岸，无需重启 Windows。请等正在下载的壁纸完成后再确认更新。更新请求不会上传个人文件、剪贴板或 Token 使用记录。两条线路均不可用时可以稍后重试。

## 从源码构建

参考 [工具链](BUILDING.md)。在 Visual Studio 2022 的 x64 开发者环境中，使用 PowerShell 7 和 Inno Setup 6.6.1。输出目录需为新的空目录。

~~~powershell
$env:CL='/utf-8'
Set-Location native-rebuild
cmake --preset windows-release -DLUME_NOTIFICATION_IDENTITY=OFF
cmake --build --preset windows-release --parallel 8 --target LumeShell LumeIconHost LumeSetupShutdown
Set-Location ..
./Build-CoveFull.ps1 -BuildRoot ../CoveOutput -Compiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
~~~

构建脚本固定校验第三方二进制。若微软引导程序更换版本，请先核验发布者和新哈希。独立分支需要替换更新仓库和公钥后才能使用自己的更新通道。仓库中不含签名私钥。

## 项目来源

基于 [HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop) 的社区分支，独立维护。保留上游作者归属和 AGPL-3.0 许可。修改与基准版本见 [COVE.md](COVE.md) 和 [SOURCE-REVISION.txt](SOURCE-REVISION.txt)。第三方组件的许可见各自声明。
