# 小猫映射桌宠 · MaoDesk

一只会跟着鼠标伸爪、在你打字时敲键盘的 Windows 桌宠。把指针停在两耳之间，小猫会闭眼。右键点它可以调整大小或退出。

## 动效演示

https://github.com/user-attachments/assets/39ab3db2-b971-44a8-9163-c33c14a6036c

## 安装

在 [v0.1 发布页](https://github.com/shortlight5980/MaoDesk/releases/tag/v0.1) 下载 `MaoDesk-v0.1-win-x64-setup.exe`，双击运行，在「选择目标位置」页指定安装目录。支持 Windows 10 1803 及以上的 x64 系统。`resource.zip` 是同一标签的完整源码。

## 从源码构建

安装带「使用 C++ 的桌面开发」工作负载的 Visual Studio 和 Windows SDK，然后在仓库根目录用 PowerShell 7 运行：

```powershell
Set-Location MaoDesk
./build.ps1
./build/Release/MaoDesk.exe
```

`MaoDesk/` 包含 C++ 源码、角色原图和图集、键位锚点、验收工具及 Inno Setup 安装脚本。根目录的脚本用于视频分析、美术对照和预览打包。详细操作见 [工程说明](MaoDesk/README.md)。
