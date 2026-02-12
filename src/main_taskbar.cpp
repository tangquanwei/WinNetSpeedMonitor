/**
 * NetSpeedMonitor - 任务栏嵌入式网速监控
 * 在Windows任务栏区域显示网速信息
 */

#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define NTDDI_VERSION 0x0A000000

#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include "NetworkMonitor.h"
#include "Config.h"

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comctl32.lib")

// 全局变量
NetworkMonitor* g_pNetMonitor = nullptr;
ConfigManager* g_pConfig = nullptr;
HWND g_hWnd = nullptr;
HWND g_hTaskbar = nullptr;
HWND g_hTrayWnd = nullptr;
HWND g_hReBarWnd = nullptr;    // 任务栏 ReBar 控件
UINT_PTR g_nTimerID = 1;
bool g_bEmbedded = false;       // 是否成功嵌入任务栏

// 系统托盘
#define WM_TRAYICON (WM_USER + 100)
NOTIFYICONDATA g_nid = {};
bool g_bTrayCreated = false;

// 字体
HFONT g_hFont = nullptr;
HFONT g_hFontSmall = nullptr;

// 当前速度字符串
wchar_t g_szUploadSpeed[32] = L"↑ 0 B/s";
wchar_t g_szDownloadSpeed[32] = L"↓ 0 B/s";

// 函数声明
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
void UpdateSpeed();
void PositionWindow();
bool EmbedInTaskbar(HINSTANCE hInstance);
void PositionEmbedded();
void CreateTrayIcon(HWND hWnd);
void RemoveTrayIcon();
void UpdateTrayTooltip();
void ShowAppContextMenu(HWND hWnd);

// 格式化速度
std::wstring FormatSpeedW(double bytesPerSec) {
    wchar_t buf[32];
    if (bytesPerSec < 1024) {
        swprintf_s(buf, L"%.0f B/s", bytesPerSec);
    } else if (bytesPerSec < 1024 * 1024) {
        swprintf_s(buf, L"%.1f KB/s", bytesPerSec / 1024);
    } else if (bytesPerSec < 1024 * 1024 * 1024) {
        swprintf_s(buf, L"%.2f MB/s", bytesPerSec / (1024 * 1024));
    } else {
        swprintf_s(buf, L"%.2f GB/s", bytesPerSec / (1024.0 * 1024 * 1024));
    }
    return buf;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    // 初始化 COM
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    
    // 初始化通用控件
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    // 加载配置
    g_pConfig = new ConfigManager();
    g_pConfig->Load();
    const AppConfig& cfg = g_pConfig->GetConfig();

    // 创建网络监控器
    g_pNetMonitor = new NetworkMonitor();

    // 创建字体
    g_hFont = CreateFontW(
        cfg.fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        cfg.fontName.c_str()
    );
    
    g_hFontSmall = CreateFontW(
        cfg.fontSizeSmall, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        cfg.fontName.c_str()
    );

    // 查找任务栏
    g_hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    g_hTrayWnd = FindWindowExW(g_hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);

    // 注册窗口类
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = nullptr;  // 自己绘制背景
    wcex.lpszClassName = L"NetSpeedTaskbarClass";
    RegisterClassExW(&wcex);

    // 根据配置选择模式
    if (cfg.embedInTaskbar) {
        g_bEmbedded = EmbedInTaskbar(hInstance);
    }

    if (!g_bEmbedded) {
        // 浮动模式: 独立 POPUP 窗口覆盖在任务栏上
        g_hWnd = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED,
            L"NetSpeedTaskbarClass",
            L"NetSpeedMonitor",
            WS_POPUP,
            0, 0, cfg.windowWidth, cfg.windowHeight,
            nullptr, nullptr, hInstance, nullptr
        );

        if (!g_hWnd) {
            MessageBoxW(nullptr, L"无法创建窗口", L"错误", MB_ICONERROR);
            return 1;
        }

        SetLayeredWindowAttributes(g_hWnd, 0, (BYTE)cfg.opacity, LWA_ALPHA);
        PositionWindow();
    }

    // 显示窗口
    ShowWindow(g_hWnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hWnd);

    // 创建系统托盘图标
    CreateTrayIcon(g_hWnd);

    // 设置定时器
    SetTimer(g_hWnd, g_nTimerID, cfg.updateInterval, nullptr);

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 清理
    RemoveTrayIcon();
    KillTimer(g_hWnd, g_nTimerID);
    DeleteObject(g_hFont);
    DeleteObject(g_hFontSmall);
    delete g_pNetMonitor;
    delete g_pConfig;
    CoUninitialize();

    return (int)msg.wParam;
}

// ============================================================================
// 嵌入任务栏模式
// 
// Windows 11 任务栏由 XAML Islands 渲染，WS_CHILD 会被 XAML 层遮盖。
// 因此"嵌入"模式实际使用 TOPMOST + 透明背景的 POPUP 窗口叠在任务栏上，
// 通过 WS_EX_LAYERED + 色键透明 实现无背景效果，看起来文字直接在任务栏上。
// ============================================================================

// 透明色键（用于嵌入模式背景透明）
static const COLORREF TRANSPARENT_KEY = RGB(1, 1, 1);

bool EmbedInTaskbar(HINSTANCE hInstance) {
    if (!g_hTaskbar) return false;

    const AppConfig& cfg = g_pConfig->GetConfig();

    // 创建 TOPMOST POPUP 窗口，使用 LAYERED 实现背景色键透明
    g_hWnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"NetSpeedTaskbarClass",
        L"NetSpeedMonitor",
        WS_POPUP,
        0, 0, cfg.windowWidth, cfg.windowHeight,
        nullptr, nullptr, hInstance, nullptr
    );

    if (!g_hWnd) {
        return false;
    }

    // 使用色键透明: TRANSPARENT_KEY 颜色的像素完全透明
    SetLayeredWindowAttributes(g_hWnd, TRANSPARENT_KEY, 0, LWA_COLORKEY);

    // 定位到任务栏上
    PositionEmbedded();

    return true;
}

void PositionEmbedded() {
    if (!g_hWnd || !g_hTaskbar || !g_pConfig) return;
    const AppConfig& cfg = g_pConfig->GetConfig();

    RECT rcTaskbar;
    GetWindowRect(g_hTaskbar, &rcTaskbar);
    int taskbarHeight = rcTaskbar.bottom - rcTaskbar.top;

    int x = 0;
    
    if (g_hTrayWnd) {
        RECT rcTray;
        GetWindowRect(g_hTrayWnd, &rcTray);
        x = rcTray.left - cfg.windowWidth - cfg.offsetX;
    } else {
        x = rcTaskbar.right - cfg.windowWidth - 200;
    }

    // 垂直居中于任务栏
    int y = rcTaskbar.top + (taskbarHeight - cfg.windowHeight) / 2 + cfg.offsetY;

    // 只在位置变化时才移动，避免不必要的重绘导致闪烁
    RECT rcCurrent;
    GetWindowRect(g_hWnd, &rcCurrent);
    if (rcCurrent.left != x || rcCurrent.top != y) {
        SetWindowPos(g_hWnd, HWND_TOPMOST, x, y, cfg.windowWidth, cfg.windowHeight,
                     SWP_NOACTIVATE);
    }
}

// ============================================================================
// 系统托盘图标
// ============================================================================
void CreateTrayIcon(HWND hWnd) {
    g_nid.cbSize = sizeof(NOTIFYICONDATA);
    g_nid.hWnd = hWnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    // 使用系统自带图标
    g_nid.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wcscpy_s(g_nid.szTip, L"NetSpeedMonitor");
    
    g_bTrayCreated = Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void RemoveTrayIcon() {
    if (g_bTrayCreated) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_bTrayCreated = false;
    }
}

void UpdateTrayTooltip() {
    if (!g_bTrayCreated) return;
    swprintf_s(g_nid.szTip, L"%s\n%s", g_szUploadSpeed, g_szDownloadSpeed);
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void ShowAppContextMenu(HWND hWnd) {
    POINT pt;
    GetCursorPos(&pt);
    
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 1, L"打开配置文件");
    AppendMenuW(hMenu, MF_STRING, 2, L"重新加载配置");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    
    // 嵌入任务栏选项
    AppendMenuW(hMenu, MF_STRING | (g_bEmbedded ? MF_CHECKED : 0), 5, L"嵌入任务栏");
    
    // 开机自启选项
    bool isAutoStart = g_pConfig ? g_pConfig->IsAutoStartEnabled() : false;
    AppendMenuW(hMenu, MF_STRING | (isAutoStart ? MF_CHECKED : 0), 4, L"开机自启");
    
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, 3, L"退出");
    
    SetForegroundWindow(hWnd);
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY,
                             pt.x, pt.y, 0, hWnd, nullptr);
    DestroyMenu(hMenu);
    PostMessage(hWnd, WM_NULL, 0, 0); // 确保菜单正确关闭
    
    switch (cmd) {
        case 1: // 打开配置文件
            if (g_pConfig) {
                ShellExecuteW(nullptr, L"open", g_pConfig->GetConfigPath().c_str(),
                             nullptr, nullptr, SW_SHOW);
            }
            break;
        case 2: // 重新加载配置
            if (g_pConfig) {
                g_pConfig->Load();
                DeleteObject(g_hFont);
                DeleteObject(g_hFontSmall);
                const AppConfig& cfg = g_pConfig->GetConfig();
                g_hFont = CreateFontW(
                    cfg.fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                    cfg.fontName.c_str()
                );
                g_hFontSmall = CreateFontW(
                    cfg.fontSizeSmall, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                    cfg.fontName.c_str()
                );
                if (!g_bEmbedded) {
                    SetLayeredWindowAttributes(g_hWnd, 0, (BYTE)cfg.opacity, LWA_ALPHA);
                }
                KillTimer(g_hWnd, g_nTimerID);
                SetTimer(g_hWnd, g_nTimerID, cfg.updateInterval, nullptr);
                if (g_bEmbedded) {
                    PositionEmbedded();
                } else {
                    PositionWindow();
                }
                InvalidateRect(g_hWnd, nullptr, FALSE);
            }
            break;
        case 3: // 退出
            PostQuitMessage(0);
            break;
        case 4: // 开机自启
            if (g_pConfig) {
                g_pConfig->SetAutoStart(!isAutoStart);
            }
            break;
        case 5: // 切换嵌入任务栏模式
            if (g_pConfig) {
                g_pConfig->GetConfig().embedInTaskbar = !g_pConfig->GetConfig().embedInTaskbar;
                g_pConfig->Save();
                MessageBoxW(hWnd, 
                    L"切换模式需要重启程序才能生效。\n点击确定后将自动重启。",
                    L"NetSpeedMonitor", MB_OK | MB_ICONINFORMATION);
                wchar_t exePath[MAX_PATH];
                GetModuleFileNameW(nullptr, exePath, MAX_PATH);
                ShellExecuteW(nullptr, L"open", exePath, nullptr, nullptr, SW_SHOW);
                PostQuitMessage(0);
            }
            break;
    }
}

void PositionWindow() {
    // 浮动模式定位
    if (!g_pConfig) return;
    const AppConfig& cfg = g_pConfig->GetConfig();

    // 如果是手动定位模式
    if (!cfg.autoPosition) {
        SetWindowPos(g_hWnd, HWND_TOPMOST, cfg.manualX, cfg.manualY, 
                     cfg.windowWidth, cfg.windowHeight,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        return;
    }

    if (!g_hTaskbar) return;

    RECT rcTaskbar;
    GetWindowRect(g_hTaskbar, &rcTaskbar);

    int taskbarHeight = rcTaskbar.bottom - rcTaskbar.top;
    
    RECT rcTray = {};
    if (g_hTrayWnd) {
        GetWindowRect(g_hTrayWnd, &rcTray);
    }

    int x, y;
    
    if (g_hTrayWnd && rcTray.left > 0) {
        x = rcTray.left - cfg.windowWidth - cfg.offsetX;
    } else {
        x = rcTaskbar.right - cfg.windowWidth - 200;
    }
    
    y = rcTaskbar.top + (taskbarHeight - cfg.windowHeight) / 2 + cfg.offsetY;

    SetWindowPos(g_hWnd, HWND_TOPMOST, x, y, cfg.windowWidth, cfg.windowHeight,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void UpdateSpeed() {
    if (!g_pNetMonitor || !g_pConfig) return;
    const AppConfig& cfg = g_pConfig->GetConfig();

    auto speed = g_pNetMonitor->GetSpeed();
    
    std::wstring upStr = cfg.uploadPrefix + L" " + FormatSpeedW(speed.uploadSpeed);
    std::wstring downStr = cfg.downloadPrefix + L" " + FormatSpeedW(speed.downloadSpeed);
    
    wcscpy_s(g_szUploadSpeed, upStr.c_str());
    wcscpy_s(g_szDownloadSpeed, downStr.c_str());

    // 更新托盘 tooltip
    UpdateTrayTooltip();

    // 重绘窗口（FALSE=不擦除背景，避免闪烁）
    InvalidateRect(g_hWnd, nullptr, FALSE);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            // 初始更新
            UpdateSpeed();
            return 0;

        case WM_ERASEBKGND:
            // 阻止系统擦除背景（防止闪烁，由 WM_PAINT 双缓冲处理）
            return 1;

        case WM_TIMER:
            if (wParam == g_nTimerID) {
                UpdateSpeed();
                if (g_bEmbedded) {
                    // 嵌入模式: 每次确保窗口在最顶层不被遮盖
                    SetWindowPos(g_hWnd, HWND_TOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    // 每10秒重新定位一次（防止任务栏尺寸变化）
                    static int embedPosCounter = 0;
                    if (++embedPosCounter >= 10) {
                        PositionEmbedded();
                        embedPosCounter = 0;
                    }
                } else {
                    // 浮动模式: 每5秒重新定位
                    static int floatPosCounter = 0;
                    if (++floatPosCounter >= 5) {
                        if (g_pConfig && g_pConfig->GetConfig().autoPosition) {
                            PositionWindow();
                        }
                        floatPosCounter = 0;
                    }
                }
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            
            if (!g_pConfig) {
                EndPaint(hWnd, &ps);
                return 0;
            }
            const AppConfig& cfg = g_pConfig->GetConfig();
            
            // 获取客户区
            RECT rcClient;
            GetClientRect(hWnd, &rcClient);

            // 创建双缓冲
            HDC hdcMem = CreateCompatibleDC(hdc);
            HBITMAP hbmMem = CreateCompatibleBitmap(hdc, rcClient.right, rcClient.bottom);
            HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, hbmMem);

            if (g_bEmbedded) {
                // 嵌入模式: 填充色键颜色作为透明背景
                HBRUSH hBrushBg = CreateSolidBrush(TRANSPARENT_KEY);
                FillRect(hdcMem, &rcClient, hBrushBg);
                DeleteObject(hBrushBg);
            } else {
                // 浮动模式: 绘制圆角矩形背景
                HBRUSH hBrush = CreateSolidBrush(cfg.backgroundColor);
                HPEN hPen = CreatePen(PS_SOLID, 1, cfg.borderColor);
                SelectObject(hdcMem, hBrush);
                SelectObject(hdcMem, hPen);
                RoundRect(hdcMem, 0, 0, rcClient.right, rcClient.bottom, cfg.cornerRadius, cfg.cornerRadius);
                DeleteObject(hBrush);
                DeleteObject(hPen);
            }

            // 设置文本属性
            SetBkMode(hdcMem, TRANSPARENT);
            SelectObject(hdcMem, g_hFont);

            int yOffset = 2;
            int lineHeight = (rcClient.bottom - 4) / 2;

            // 绘制上传速度（上半部分）
            if (cfg.showUpload) {
                RECT rcUp = { 5, yOffset, rcClient.right - 5, yOffset + lineHeight };
                SetTextColor(hdcMem, cfg.uploadColor);
                DrawTextW(hdcMem, g_szUploadSpeed, -1, &rcUp, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }

            // 绘制下载速度（下半部分）
            if (cfg.showDownload) {
                RECT rcDown = { 5, yOffset + lineHeight, rcClient.right - 5, rcClient.bottom - 2 };
                SetTextColor(hdcMem, cfg.downloadColor);
                DrawTextW(hdcMem, g_szDownloadSpeed, -1, &rcDown, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }

            // 复制到屏幕
            BitBlt(hdc, 0, 0, rcClient.right, rcClient.bottom, hdcMem, 0, 0, SRCCOPY);

            // 清理
            SelectObject(hdcMem, hbmOld);
            DeleteObject(hbmMem);
            DeleteDC(hdcMem);

            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_LBUTTONDOWN:
            // 嵌入模式不允许拖动
            if (!g_bEmbedded) {
                ReleaseCapture();
                SendMessage(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            }
            return 0;

        case WM_EXITSIZEMOVE:
            // 拖动结束后保存位置（仅浮动模式）
            if (!g_bEmbedded && g_pConfig) {
                RECT rc;
                GetWindowRect(hWnd, &rc);
                g_pConfig->SetManualPosition(rc.left, rc.top);
            }
            return 0;

        case WM_RBUTTONUP:
            // 右键菜单（窗口上右键）
            ShowAppContextMenu(hWnd);
            return 0;

        case WM_TRAYICON:
            // 系统托盘图标消息
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                ShowAppContextMenu(hWnd);
            }
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
    }
}
