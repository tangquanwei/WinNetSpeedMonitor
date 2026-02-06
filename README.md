# NetSpeedMonitor - Windows 11 网络网速监控

一个轻量级的 Windows 11 网络网速监控工具，在任务栏区域显示实时的上传/下载速度。

## 功能特性

- ✅ 实时显示上传/下载速度
- ✅ 任务栏区域显示（系统托盘左侧）
- ✅ 圆角半透明窗口设计
- ✅ 支持拖拽移动
- ✅ 可配置颜色、字体、透明度
- ✅ 支持开机自启动
- ✅ 记忆窗口位置
- ✅ INI 配置文件

## 系统要求

- Windows 10 / Windows 11
- 无需安装任何运行时

## 编译方法

### 方法一：使用 CMake + Visual Studio

1. **安装依赖**
   - Visual Studio 2019/2022 (带 C++ 桌面开发组件)
   - CMake 3.20+

2. **配置和编译**
   ```powershell
   # 创建构建目录
   mkdir build
   cd build
   
   # 配置项目
   cmake .. -G "Visual Studio 17 2022" -A x64
   
   # 编译 Release 版本
   cmake --build . --config Release
   ```

3. **输出文件**
   编译后的 `NetSpeedMonitor.exe` 位于 `build/bin/Release/` 目录

### 方法二：使用 MSVC 命令行

```powershell
# 打开 "Developer Command Prompt for VS"
cd src

cl /EHsc /O2 /MT /DUNICODE /D_UNICODE ^
   main.cpp NetworkMonitor.cpp FloatingWindow.cpp TrayIcon.cpp Resource.rc ^
   /Fe:NetSpeedMonitor.exe ^
   /link /SUBSYSTEM:WINDOWS ^
   iphlpapi.lib gdiplus.lib comctl32.lib user32.lib gdi32.lib shell32.lib advapi32.lib
```

### 方法三：使用 build.bat 脚本

```powershell
# 确保已安装 Visual Studio 和 CMake
.\build.bat
```

## 使用说明

### 操作方式

| 操作 | 功能 |
|------|------|
| 左键拖拽 | 移动窗口位置（自动保存） |
| 右键点击 | 打开菜单 |

### 右键菜单

- **打开配置文件** - 用记事本打开 config.ini
- **重新加载配置** - 不重启程序应用新配置
- **开机自启** - 切换开机启动（✓ 表示已启用）
- **退出** - 退出程序

## 配置文件

程序首次运行时会在 EXE 同目录下生成 `config.ini` 配置文件。

### 配置项说明

```ini
[Window]
Width=110          # 窗口宽度
Height=40          # 窗口高度
CornerRadius=8     # 圆角半径
Opacity=255        # 透明度 (0-255)

[Colors]
Upload=76,175,80       # 上传颜色 (R,G,B) 绿色
Download=33,150,243    # 下载颜色 蓝色
Background=32,32,32    # 背景色 深灰
Border=64,64,64        # 边框色

[Font]
Name=Segoe UI      # 字体名称
Size=14            # 字体大小
SizeSmall=12       # 小字体大小

[Update]
Interval=1000      # 刷新间隔 (毫秒, 100-10000)

[Position]
Mode=auto          # 定位模式: auto(自动) / manual(手动)
OffsetX=5          # 自动模式 X 偏移
OffsetY=0          # 自动模式 Y 偏移
ManualX=0          # 手动模式 X 坐标
ManualY=0          # 手动模式 Y 坐标

[Display]
ShowUpload=1       # 显示上传速度 (0/1)
ShowDownload=1     # 显示下载速度 (0/1)
UploadPrefix=↑     # 上传前缀符号
DownloadPrefix=↓   # 下载前缀符号
```

### 配置生效方式

1. 右键点击窗口 → **"重新加载配置"**
2. 或重启程序

## 项目结构

```
win_monitor/
├── CMakeLists.txt          # CMake 构建配置
├── README.md               # 项目说明
├── build.bat               # 快速编译脚本
└── src/
    ├── main_taskbar.cpp    # 程序入口（任务栏版本）
    ├── NetworkMonitor.h    # 网络监控类
    ├── NetworkMonitor.cpp
    ├── Config.h            # 配置管理类
    ├── Config.cpp
    ├── resource.h          # 资源定义
    ├── Resource.rc         # 资源文件
    └── icon.ico            # 应用图标
```

## 技术实现

- **网络监控**: 使用 IP Helper API (`GetIfTable`) 获取网络接口流量
- **窗口显示**: 使用 Win32 Layered Window + GDI 实现半透明圆角窗口
- **配置管理**: INI 文件 (`GetPrivateProfileString` / `WritePrivateProfileString`)
- **开机启动**: 通过注册表 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 实现

## 性能指标

| 指标 | 数值 |
|------|------|
| 内存占用 | < 5 MB |
| CPU 占用 | < 0.1% |
| 文件大小 | < 500 KB |
| 启动时间 | < 100ms |

## 许可证

MIT License

## 更新日志

### v1.0.0 (2026-02-06)
- 初始版本发布
- 支持实时网速监控
- 支持开机自启动
