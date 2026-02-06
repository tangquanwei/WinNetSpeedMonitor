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
UINT_PTR g_nTimerID = 1;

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
HWND FindTaskbarInsertAfter();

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

    // 注册窗口类
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = CreateSolidBrush(cfg.backgroundColor);
    wcex.lpszClassName = L"NetSpeedTaskbarClass";
    RegisterClassExW(&wcex);

    // 查找任务栏
    g_hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    g_hTrayWnd = FindWindowExW(g_hTaskbar, nullptr, L"TrayNotifyWnd", nullptr);

    // 创建工具窗口 - 不在任务栏显示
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

    // 设置窗口透明度
    SetLayeredWindowAttributes(g_hWnd, 0, (BYTE)cfg.opacity, LWA_ALPHA);

    // 定位窗口到任务栏区域
    PositionWindow();

    // 显示窗口
    ShowWindow(g_hWnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hWnd);

    // 设置定时器
    SetTimer(g_hWnd, g_nTimerID, cfg.updateInterval, nullptr);

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 清理
    KillTimer(g_hWnd, g_nTimerID);
    DeleteObject(g_hFont);
    DeleteObject(g_hFontSmall);
    delete g_pNetMonitor;
    delete g_pConfig;
    CoUninitialize();

    return (int)msg.wParam;
}

void PositionWindow() {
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

    // 获取任务栏位置（底部）
    int taskbarHeight = rcTaskbar.bottom - rcTaskbar.top;
    
    // 定位到任务栏右侧，系统托盘区域左边
    RECT rcTray = {};
    if (g_hTrayWnd) {
        GetWindowRect(g_hTrayWnd, &rcTray);
    }

    int x, y;
    
    // 将窗口放在托盘区域左边
    if (g_hTrayWnd && rcTray.left > 0) {
        x = rcTray.left - cfg.windowWidth - cfg.offsetX;
    } else {
        // 如果找不到托盘，放在任务栏右侧
        x = rcTaskbar.right - cfg.windowWidth - 200;
    }
    
    // 垂直居中于任务栏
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

    // 重绘窗口
    InvalidateRect(g_hWnd, nullptr, TRUE);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            // 初始更新
            UpdateSpeed();
            return 0;

        case WM_TIMER:
            if (wParam == g_nTimerID) {
                UpdateSpeed();
                // 定期重新定位（以防任务栏大小改变，仅自动模式）
                if (g_pConfig && g_pConfig->GetConfig().autoPosition) {
                    static int positionCounter = 0;
                    if (++positionCounter >= 5) {
                        PositionWindow();
                        positionCounter = 0;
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

            // 填充背景 - 使用圆角矩形
            HBRUSH hBrush = CreateSolidBrush(cfg.backgroundColor);
            HPEN hPen = CreatePen(PS_SOLID, 1, cfg.borderColor);
            SelectObject(hdcMem, hBrush);
            SelectObject(hdcMem, hPen);
            RoundRect(hdcMem, 0, 0, rcClient.right, rcClient.bottom, cfg.cornerRadius, cfg.cornerRadius);
            DeleteObject(hBrush);
            DeleteObject(hPen);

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
            // 允许拖动窗口
            ReleaseCapture();
            SendMessage(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;

        case WM_EXITSIZEMOVE:
            // 拖动结束后保存位置
            if (g_pConfig) {
                RECT rc;
                GetWindowRect(hWnd, &rc);
                g_pConfig->SetManualPosition(rc.left, rc.top);
            }
            return 0;

        case WM_RBUTTONUP: {
            // 右键菜单
            POINT pt;
            GetCursorPos(&pt);
            
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, 1, L"打开配置文件");
            AppendMenuW(hMenu, MF_STRING, 2, L"重新加载配置");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
            
            // 开机自启选项
            bool isAutoStart = g_pConfig ? g_pConfig->IsAutoStartEnabled() : false;
            AppendMenuW(hMenu, MF_STRING | (isAutoStart ? MF_CHECKED : 0), 4, L"开机自启");
            
            AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(hMenu, MF_STRING, 3, L"退出");
            
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY,
                                     pt.x, pt.y, 0, hWnd, nullptr);
            DestroyMenu(hMenu);
            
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
                        // 重新创建字体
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
                        // 更新窗口透明度
                        SetLayeredWindowAttributes(g_hWnd, 0, (BYTE)cfg.opacity, LWA_ALPHA);
                        // 重新设置定时器
                        KillTimer(g_hWnd, g_nTimerID);
                        SetTimer(g_hWnd, g_nTimerID, cfg.updateInterval, nullptr);
                        // 重新定位
                        PositionWindow();
                        InvalidateRect(g_hWnd, nullptr, TRUE);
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
            }
            return 0;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
    }
}
