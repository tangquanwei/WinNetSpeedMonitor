# Windows 11 网络网速监控浮窗 - C++ 技术方案文档

## 1. 项目概述

### 1.1 目标
使用 C++ 开发一个轻量级的 Windows 11 网络网速监控工具，在任务栏区域显示实时的上传/下载速度浮窗。

### 1.2 核心优势
- **零依赖**：无需安装任何运行时
- **极致性能**：内存占用 < 5MB，CPU 占用 < 0.1%
- **体积小巧**：编译后仅 100-500 KB
- **启动迅速**：毫秒级启动

---

## 2. 技术选型

### 2.1 UI 框架对比

| 框架 | 优点 | 缺点 | 推荐度 |
|------|------|------|--------|
| **Win32 API** | 无依赖、体积最小、性能最佳 | 开发复杂、代码量大 | ⭐⭐⭐⭐⭐ |
| **Qt** | 跨平台、功能丰富 | 依赖大、打包体积大 | ⭐⭐⭐ |
| **wxWidgets** | 跨平台、原生外观 | 学习曲线陡 | ⭐⭐⭐ |
| **Dear ImGui** | 现代、易用 | 需要渲染后端 | ⭐⭐⭐ |

### 2.2 推荐方案：纯 Win32 API

**选择理由：**
1. 零外部依赖，单个 EXE 文件
2. 性能最优，资源占用最低
3. Windows 原生支持，兼容性最好
4. 适合小型工具类应用

---

## 3. 系统架构设计

### 3.1 整体架构

```
┌─────────────────────────────────────────────────────────┐
│                    UI 层 (Win32 GDI/GDI+)               │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐   │
│  │  浮窗窗口    │  │  托盘图标    │  │  上下文菜单  │   │
│  │  (Layered)   │  │  (NotifyIcon)│  │  (PopupMenu) │   │
│  └──────────────┘  └──────────────┘  └──────────────┘   │
├─────────────────────────────────────────────────────────┤
│                    业务逻辑层                            │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐   │
│  │  速度监控器  │  │  数据格式化  │  │  配置管理    │   │
│  │  (Timer)     │  │  (Formatter) │  │  (INI/Reg)   │   │
│  └──────────────┘  └──────────────┘  └──────────────┘   │
├─────────────────────────────────────────────────────────┤
│                    系统接口层                            │
│  ┌─────────────────────────────────────────────────┐    │
│  │     IP Helper API (GetIfTable2 / GetIfEntry2)    │    │
│  └─────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────┘
```

### 3.2 核心组件

| 组件 | 职责 | 关键 API |
|------|------|----------|
| NetworkMonitor | 采集网络流量数据 | GetIfTable2, GetIfEntry2 |
| FloatingWindow | 显示浮窗 UI | CreateWindowEx, UpdateLayeredWindow |
| TrayIcon | 系统托盘管理 | Shell_NotifyIcon |
| ConfigManager | 配置读写 | GetPrivateProfileString |

---

## 4. 功能详细设计

### 4.1 浮窗显示效果

```
┌────────────────────┐
│  ▲ 1.25 MB/s       │  <- 上传 (绿色箭头)
│  ▼ 23.8 MB/s       │  <- 下载 (蓝色箭头)
└────────────────────┘

尺寸：120 x 48 像素
背景：半透明黑色 (#DD000000)
圆角：5px
字体：Microsoft YaHei UI, 10pt
```

### 4.2 窗口特性

- **Layered Window**：支持透明度和圆角
- **WS_EX_TOPMOST**：始终置顶
- **WS_EX_TOOLWINDOW**：不在任务栏显示
- **鼠标拖拽移动**
- **双击打开设置**

### 4.3 系统托盘菜单

```
┌─────────────────────┐
│ ✓ 显示浮窗          │
│ ✓ 置顶显示          │
├─────────────────────┤
│   透明度 ►          │ → 100% / 80% / 60%
│   刷新间隔 ►        │ → 0.5秒 / 1秒 / 2秒
├─────────────────────┤
│ □ 开机自动启动      │
├─────────────────────┤
│   退出              │
└─────────────────────┘
```

---

## 5. 关键技术实现

### 5.1 获取网络速度（IP Helper API）

```cpp
#include <iphlpapi.h>
#include <winsock2.h>
#pragma comment(lib, "iphlpapi.lib")

class NetworkMonitor {
private:
    ULONG64 lastBytesRecv = 0;
    ULONG64 lastBytesSent = 0;
    ULONGLONG lastTickCount = 0;

public:
    struct SpeedInfo {
        double downloadSpeed;  // bytes per second
        double uploadSpeed;
    };

    SpeedInfo GetSpeed() {
        PMIB_IF_TABLE2 pIfTable = nullptr;
        SpeedInfo speed = {0, 0};
        
        if (GetIfTable2(&pIfTable) != NO_ERROR) {
            return speed;
        }

        ULONG64 totalBytesRecv = 0;
        ULONG64 totalBytesSent = 0;

        for (ULONG i = 0; i < pIfTable->NumEntries; i++) {
            MIB_IF_ROW2& row = pIfTable->Table[i];
            
            // 过滤：只统计活动的物理网卡
            if (row.OperStatus == IfOperStatusUp &&
                row.Type != IF_TYPE_SOFTWARE_LOOPBACK &&
                row.InterfaceAndOperStatusFlags.FilterInterface == 0) {
                
                totalBytesRecv += row.InOctets;
                totalBytesSent += row.OutOctets;
            }
        }

        ULONGLONG currentTick = GetTickCount64();
        double elapsed = (currentTick - lastTickCount) / 1000.0;

        if (lastTickCount > 0 && elapsed > 0) {
            speed.downloadSpeed = (totalBytesRecv - lastBytesRecv) / elapsed;
            speed.uploadSpeed = (totalBytesSent - lastBytesSent) / elapsed;
        }

        lastBytesRecv = totalBytesRecv;
        lastBytesSent = totalBytesSent;
        lastTickCount = currentTick;

        FreeMibTable(pIfTable);
        return speed;
    }
};
```

### 5.2 创建分层窗口（Layered Window）

```cpp
#include <windows.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

class FloatingWindow {
private:
    HWND hwnd;
    int width = 120;
    int height = 48;

public:
    bool Create(HINSTANCE hInstance) {
        // 注册窗口类
        WNDCLASSEX wc = {0};
        wc.cbSize = sizeof(WNDCLASSEX);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInstance;
        wc.lpszClassName = L"NetSpeedMonitor";
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassEx(&wc);

        // 创建分层窗口
        hwnd = CreateWindowEx(
            WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            L"NetSpeedMonitor",
            L"Net Speed",
            WS_POPUP,
            100, 100, width, height,
            NULL, NULL, hInstance, this
        );

        return hwnd != NULL;
    }

    void UpdateDisplay(double download, double upload) {
        // 创建兼容DC和位图
        HDC screenDC = GetDC(NULL);
        HDC memDC = CreateCompatibleDC(screenDC);
        HBITMAP hBitmap = CreateCompatibleBitmap(screenDC, width, height);
        SelectObject(memDC, hBitmap);

        // 使用 GDI+ 绘制
        Gdiplus::Graphics graphics(memDC);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // 绘制圆角矩形背景
        Gdiplus::SolidBrush bgBrush(Gdiplus::Color(220, 30, 30, 30));
        Gdiplus::GraphicsPath path;
        CreateRoundRectPath(path, 0, 0, width, height, 8);
        graphics.FillPath(&bgBrush, &path);

        // 绘制速度文本
        Gdiplus::FontFamily fontFamily(L"Microsoft YaHei UI");
        Gdiplus::Font font(&fontFamily, 10, Gdiplus::FontStyleRegular);
        Gdiplus::SolidBrush textBrush(Gdiplus::Color(255, 255, 255, 255));
        
        wchar_t downloadStr[32], uploadStr[32];
        FormatSpeed(download, downloadStr);
        FormatSpeed(upload, uploadStr);

        // 上传（绿色箭头）
        Gdiplus::SolidBrush greenBrush(Gdiplus::Color(255, 76, 175, 80));
        graphics.DrawString(L"▲", -1, &font, Gdiplus::PointF(8, 4), &greenBrush);
        graphics.DrawString(uploadStr, -1, &font, Gdiplus::PointF(24, 4), &textBrush);

        // 下载（蓝色箭头）
        Gdiplus::SolidBrush blueBrush(Gdiplus::Color(255, 33, 150, 243));
        graphics.DrawString(L"▼", -1, &font, Gdiplus::PointF(8, 24), &blueBrush);
        graphics.DrawString(downloadStr, -1, &font, Gdiplus::PointF(24, 24), &textBrush);

        // 更新分层窗口
        POINT ptSrc = {0, 0};
        SIZE sizeWnd = {width, height};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        
        POINT ptDst;
        RECT rc;
        GetWindowRect(hwnd, &rc);
        ptDst.x = rc.left;
        ptDst.y = rc.top;

        UpdateLayeredWindow(hwnd, screenDC, &ptDst, &sizeWnd, 
                          memDC, &ptSrc, 0, &blend, ULW_ALPHA);

        // 清理
        DeleteObject(hBitmap);
        DeleteDC(memDC);
        ReleaseDC(NULL, screenDC);
    }

private:
    void FormatSpeed(double bytesPerSec, wchar_t* buffer) {
        if (bytesPerSec < 1024) {
            swprintf(buffer, 32, L"%.0f B/s", bytesPerSec);
        } else if (bytesPerSec < 1024 * 1024) {
            swprintf(buffer, 32, L"%.1f KB/s", bytesPerSec / 1024);
        } else if (bytesPerSec < 1024 * 1024 * 1024) {
            swprintf(buffer, 32, L"%.2f MB/s", bytesPerSec / (1024 * 1024));
        } else {
            swprintf(buffer, 32, L"%.2f GB/s", bytesPerSec / (1024 * 1024 * 1024));
        }
    }
};
```

### 5.3 系统托盘实现

```cpp
class TrayIcon {
private:
    NOTIFYICONDATA nid = {0};
    HWND hwnd;
    UINT WM_TRAYICON = WM_USER + 1;

public:
    bool Create(HWND parentHwnd, HICON hIcon) {
        hwnd = parentHwnd;
        
        nid.cbSize = sizeof(NOTIFYICONDATA);
        nid.hWnd = hwnd;
        nid.uID = 1;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_TRAYICON;
        nid.hIcon = hIcon;
        wcscpy_s(nid.szTip, L"网速监控");

        return Shell_NotifyIcon(NIM_ADD, &nid);
    }

    void UpdateTooltip(double download, double upload) {
        wchar_t tip[128];
        swprintf(tip, 128, L"↓ %.2f MB/s\n↑ %.2f MB/s", 
                download / (1024*1024), upload / (1024*1024));
        wcscpy_s(nid.szTip, tip);
        Shell_NotifyIcon(NIM_MODIFY, &nid);
    }

    void ShowContextMenu() {
        HMENU hMenu = CreatePopupMenu();
        AppendMenu(hMenu, MF_STRING, 1, L"显示浮窗");
        AppendMenu(hMenu, MF_STRING, 2, L"置顶显示");
        AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenu(hMenu, MF_STRING, 3, L"开机启动");
        AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenu(hMenu, MF_STRING, 4, L"退出");

        POINT pt;
        GetCursorPos(&pt);
        SetForegroundWindow(hwnd);
        TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
        DestroyMenu(hMenu);
    }

    void Remove() {
        Shell_NotifyIcon(NIM_DELETE, &nid);
    }
};
```

### 5.4 开机自启动

```cpp
class StartupManager {
public:
    static bool SetAutoStart(bool enable) {
        HKEY hKey;
        LONG result = RegOpenKeyEx(
            HKEY_CURRENT_USER,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_WRITE, &hKey
        );
        
        if (result != ERROR_SUCCESS) return false;

        if (enable) {
            wchar_t exePath[MAX_PATH];
            GetModuleFileName(NULL, exePath, MAX_PATH);
            result = RegSetValueEx(hKey, L"NetSpeedMonitor", 0, REG_SZ,
                (BYTE*)exePath, (wcslen(exePath) + 1) * sizeof(wchar_t));
        } else {
            result = RegDeleteValue(hKey, L"NetSpeedMonitor");
        }

        RegCloseKey(hKey);
        return result == ERROR_SUCCESS;
    }

    static bool IsAutoStartEnabled() {
        HKEY hKey;
        LONG result = RegOpenKeyEx(
            HKEY_CURRENT_USER,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_READ, &hKey
        );
        
        if (result != ERROR_SUCCESS) return false;

        wchar_t value[MAX_PATH];
        DWORD size = sizeof(value);
        result = RegQueryValueEx(hKey, L"NetSpeedMonitor", NULL, NULL, 
                                (BYTE*)value, &size);
        RegCloseKey(hKey);
        
        return result == ERROR_SUCCESS;
    }
};
```

### 5.5 主程序入口

```cpp
#include <windows.h>
#include <gdiplus.h>

// 全局变量
NetworkMonitor g_netMonitor;
FloatingWindow g_floatWnd;
TrayIcon g_trayIcon;
UINT_PTR g_timerId = 0;

// 定时器回调 - 更新速度
void CALLBACK TimerProc(HWND hwnd, UINT msg, UINT_PTR id, DWORD time) {
    auto speed = g_netMonitor.GetSpeed();
    g_floatWnd.UpdateDisplay(speed.downloadSpeed, speed.uploadSpeed);
    g_trayIcon.UpdateTooltip(speed.downloadSpeed, speed.uploadSpeed);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    // 初始化 GDI+
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

    // 单实例检查
    HANDLE hMutex = CreateMutex(NULL, TRUE, L"NetSpeedMonitor_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0;
    }

    // 创建浮窗
    if (!g_floatWnd.Create(hInstance)) {
        return -1;
    }

    // 创建托盘图标
    HICON hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_ICON1));
    g_trayIcon.Create(g_floatWnd.GetHwnd(), hIcon);

    // 启动定时器（每秒更新一次）
    g_timerId = SetTimer(NULL, 0, 1000, TimerProc);

    // 首次采样初始化
    g_netMonitor.GetSpeed();

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 清理
    KillTimer(NULL, g_timerId);
    g_trayIcon.Remove();
    Gdiplus::GdiplusShutdown(gdiplusToken);
    CloseHandle(hMutex);

    return (int)msg.wParam;
}
```

---

## 6. 项目结构

```
NetSpeedMonitor/
├── NetSpeedMonitor.sln              # VS 解决方案
├── NetSpeedMonitor/
│   ├── NetSpeedMonitor.vcxproj      # 项目文件
│   ├── main.cpp                     # 程序入口
│   ├── NetworkMonitor.h             # 网络监控类
│   ├── NetworkMonitor.cpp
│   ├── FloatingWindow.h             # 浮窗类
│   ├── FloatingWindow.cpp
│   ├── TrayIcon.h                   # 托盘图标类
│   ├── TrayIcon.cpp
│   ├── ConfigManager.h              # 配置管理
│   ├── ConfigManager.cpp
│   ├── StartupManager.h             # 启动管理
│   ├── resource.h                   # 资源定义
│   ├── Resource.rc                  # 资源文件
│   └── icon.ico                     # 应用图标
└── README.md
```

---

## 7. 编译配置

### 7.1 Visual Studio 项目设置

```xml
<!-- 关键编译选项 -->
<PropertyGroup>
  <CharacterSet>Unicode</CharacterSet>
  <RuntimeLibrary>MultiThreaded</RuntimeLibrary>  <!-- 静态链接 CRT -->
</PropertyGroup>

<ItemDefinitionGroup>
  <Link>
    <SubSystem>Windows</SubSystem>
    <AdditionalDependencies>
      iphlpapi.lib;gdiplus.lib;comctl32.lib;%(AdditionalDependencies)
    </AdditionalDependencies>
  </Link>
</ItemDefinitionGroup>
```

### 7.2 CMake 配置（可选）

```cmake
cmake_minimum_required(VERSION 3.20)
project(NetSpeedMonitor)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(NetSpeedMonitor WIN32
    src/main.cpp
    src/NetworkMonitor.cpp
    src/FloatingWindow.cpp
    src/TrayIcon.cpp
    src/ConfigManager.cpp
    resources/Resource.rc
)

target_link_libraries(NetSpeedMonitor PRIVATE
    iphlpapi
    gdiplus
    comctl32
)

# 设置输出名称
set_target_properties(NetSpeedMonitor PROPERTIES
    OUTPUT_NAME "NetSpeedMonitor"
    WIN32_EXECUTABLE TRUE
)
```

### 7.3 编译命令

```powershell
# 使用 MSVC 命令行编译
cl /EHsc /O2 /MT /DUNICODE /D_UNICODE ^
   main.cpp NetworkMonitor.cpp FloatingWindow.cpp TrayIcon.cpp ^
   /link /SUBSYSTEM:WINDOWS ^
   iphlpapi.lib gdiplus.lib comctl32.lib user32.lib gdi32.lib shell32.lib
```

---

## 8. 开发计划

### 第一阶段：核心框架（2-3 小时）
- [x] 项目结构搭建
- [ ] NetworkMonitor 类实现
- [ ] 基础窗口创建
- [ ] 定时器机制

### 第二阶段：UI 实现（2-3 小时）
- [ ] 分层窗口 + GDI+ 绘制
- [ ] 窗口拖拽
- [ ] 系统托盘

### 第三阶段：功能完善（1-2 小时）
- [ ] 右键菜单
- [ ] 配置持久化
- [ ] 开机启动

### 第四阶段：优化发布（1 小时）
- [ ] Release 编译优化
- [ ] 资源嵌入
- [ ] 测试打包

---

## 9. 性能优化

### 9.1 内存优化
- 使用静态 CRT 链接（/MT）
- 避免频繁内存分配
- 复用 GDI+ 对象

### 9.2 CPU 优化
- 定时器间隔可配置（默认 1 秒）
- 仅在数值变化时重绘
- 使用双缓冲避免闪烁

### 9.3 预期性能指标

| 指标 | 目标值 |
|------|--------|
| 内存占用 | < 5 MB |
| CPU 占用 | < 0.1% |
| 启动时间 | < 100ms |
| 文件大小 | < 500 KB |

---

## 10. 与 C# 方案对比

| 对比项 | C++ (Win32) | C# (WPF) |
|--------|-------------|----------|
| 文件大小 | ~200 KB | ~10 MB (含运行时) |
| 内存占用 | ~3 MB | ~30 MB |
| 启动速度 | 极快 | 较慢 |
| 开发难度 | 高 | 中等 |
| 依赖项 | 无 | .NET Runtime |
| 维护成本 | 高 | 低 |
| UI 美观度 | 一般 | 优秀 |

---

## 11. 总结

C++ Win32 方案适合追求**极致性能和零依赖**的场景：

✅ **优点：**
- 单文件分发，无需安装
- 资源占用极低
- 启动速度快
- 兼容性好

❌ **缺点：**
- 开发周期较长
- 代码量大
- UI 定制较复杂

**建议**：如果对性能和体积有严格要求，选择 C++ 方案；如果追求开发效率和 UI 美观，建议选择 C# WPF 方案。

---

是否开始按照此方案进行 C++ 代码开发？
