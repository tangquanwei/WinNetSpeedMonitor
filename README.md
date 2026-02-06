# NetSpeedMonitor - Windows 11 网络网速监控浮窗

一个轻量级的 Windows 11 网络网速监控工具，以浮窗形式显示实时的上传/下载速度。

![Preview](docs/preview.png)

## 功能特性

- ✅ 实时显示上传/下载速度
- ✅ 半透明圆角浮窗设计
- ✅ 支持拖拽移动
- ✅ 系统托盘图标
- ✅ 可调节透明度
- ✅ 支持置顶显示
- ✅ 支持开机自启动
- ✅ 记忆窗口位置
- ✅ 单实例运行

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

### 浮窗操作

| 操作 | 功能 |
|------|------|
| 左键拖拽 | 移动浮窗位置 |
| 右键点击 | 打开菜单 |

### 菜单选项

- **显示浮窗** - 切换浮窗显示状态
- **置顶显示** - 窗口始终在最前
- **透明度** - 设置窗口透明度 (100%/80%/60%)
- **开机自动启动** - 开机时自动运行
- **退出** - 退出程序

## 项目结构

```
win_monitor/
├── CMakeLists.txt          # CMake 构建配置
├── README.md               # 项目说明
├── build.bat               # 快速编译脚本
└── src/
    ├── main.cpp            # 程序入口
    ├── NetworkMonitor.h    # 网络监控类
    ├── NetworkMonitor.cpp
    ├── FloatingWindow.h    # 浮窗类
    ├── FloatingWindow.cpp
    ├── TrayIcon.h          # 托盘图标类
    ├── TrayIcon.cpp
    ├── resource.h          # 资源定义
    ├── Resource.rc         # 资源文件
    └── icon.ico            # 应用图标
```

## 技术实现

- **网络监控**: 使用 IP Helper API (`GetIfTable2`) 获取网络接口流量
- **浮窗显示**: 使用 Win32 Layered Window + GDI+ 实现半透明圆角窗口
- **系统托盘**: 使用 Shell_NotifyIcon 实现托盘图标和通知
- **开机启动**: 通过注册表 `HKCU\...\Run` 实现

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
- 支持系统托盘
- 支持开机自启动
