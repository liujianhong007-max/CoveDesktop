# 泊岸双线路发布

在 x64 Visual Studio 开发者 PowerShell 7.3 或更高版本中运行。需要 CMake、Inno Setup、更新签名密钥和 Git。正式上传还需要已经登录的 gh、cnb.cmd，以及指向项目的 origin 和 cnb。先更新源码版本并提交，确保主分支上的 updates.json 仍指向上一次发布。

默认仅构建和验证。每次使用新的输出目录。Previous 指向留档的干净发布目录，不能用用户正在运行的安装目录。保留每次正式发布的 package 文件夹和完整安装包。

~~~powershell
$options = @{
  BuildRoot = 'D:\CovePublish28\next-build'
  Previous = @('D:\CovePublish28\lab35b\package','D:\CovePublish28\lab34c\package')
  Compiler = 'ISCC.exe'
}
./Release-Cove.ps1 @options
~~~

仅在已获准公开发布时，使用全新目录运行 ./Release-Cove.ps1 @options -Publish -Notes .\release-notes.md。发布说明应放在源码目录外或妥善提交。-RehearseExisting 只用于复测可信的本地构建，禁止与 -Publish 共用。

脚本按版本号取传入的最近五个目录，逐个构建直达补丁。文件清单不兼容、补丁不比完整包小时使用完整包。早期 36 客户端仅读取 delta，因此有 36 补丁时始终优先放入该字段。其他版本使用 deltas。35 及更早的自动更新器仍下载完整包。

验证包括五项更新和管理器测试、两种安装器的文件比对、各补丁的升级、锁定失败、手动回滚、中断恢复、损坏基线和签名验证。发布时会先推送源码标签与安装资源，匿名下载比对两个站点的文件哈希，再提交并推送签名清单。两个站点的推送各自独立。如果最后一步部分失败，检查两边 main 后向落后的远程补推同一清单提交，不要强推或替换已公开的同名文件。
