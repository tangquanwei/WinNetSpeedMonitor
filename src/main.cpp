/*
 * NetSpeedMonitor - Windows 11 网络网速监控浮窗
 * 
 * 主程序入口
 */

#include <windows.h>
#include <commctrl.h>
#include "NetworkMonitor.h"
#include "FloatingWindow.h"
#include "TrayIcon.h"
#include "resource.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// 全局变量
static NetworkMonitor g_netMonitor;
static FloatingWindow g_floatWnd;
static TrayIcon g_trayIcon;
static UINT_PTR g_timerId = 0;
static HWND g_hwndMain = nullptr;
static HINSTANCE g_hInstance = nullptr;

// 隐藏窗口类名（用于消息处理）
static const wchar_t* MAIN_WND_CLASS = L"NetSpeedMonitorMainWnd";

// 更新间隔（毫秒）
static const UINT UPDATE_INTERVAL = 1000;

// 定时器回调
void CALLBACK TimerProc(HWND hwnd, UINT msg, UINT_PTR id, DWORD time)
{
    SpeedInfo speed = g_netMonitor.GetSpeed();
    g_floatWnd.UpdateDisplay(speed.downloadSpeed, speed.uploadSpeed);
    g_trayIcon.UpdateTooltip(speed.downloadSpeed, speed.uploadSpeed);
}

// 主窗口过程（隐藏窗口，用于处理托盘消息和菜单命令）
LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_TRAYICON:
        // 托盘图标消息
        switch (LOWORD(lParam)) {
        case WM_LBUTTONUP:
            // 左键点击：切换浮窗显示
            g_floatWnd.Show(!g_floatWnd.IsVisible());
            break;
            
        case WM_RBUTTONUP:
            // 右键点击：显示菜单
            g_trayIcon.ShowContextMenu(hwnd, 
                g_floatWnd.IsVisible(), 
                g_floatWnd.IsTopmost(),
                TrayIcon::IsAutoStartEnabled());
            break;
        }
        return 0;

    case WM_COMMAND:
        // 菜单命令
        switch (LOWORD(wParam)) {
        case ID_MENU_SHOW:
            g_floatWnd.Show(!g_floatWnd.IsVisible());
            break;
            
        case ID_MENU_TOPMOST:
            g_floatWnd.SetTopmost(!g_floatWnd.IsTopmost());
            break;
            
        case ID_MENU_OPACITY_100:
            g_floatWnd.SetOpacity(255);
            break;
            
        case ID_MENU_OPACITY_80:
            g_floatWnd.SetOpacity(204);  // 255 * 0.8
            break;
            
        case ID_MENU_OPACITY_60:
            g_floatWnd.SetOpacity(153);  // 255 * 0.6
            break;
            
        case ID_MENU_AUTOSTART:
            {
                bool currentState = TrayIcon::IsAutoStartEnabled();
                TrayIcon::SetAutoStart(!currentState);
            }
            break;
            
        case ID_MENU_EXIT:
            PostQuitMessage(0);
            break;
        }
        return 0;

    case WM_CONTEXTMENU:
        // 浮窗右键菜单
        g_trayIcon.ShowContextMenu(hwnd, 
            g_floatWnd.IsVisible(), 
            g_floatWnd.IsTopmost(),
            TrayIcon::IsAutoStartEnabled());
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
}

// 创建隐藏的主窗口
HWND CreateMainWindow(HINSTANCE hInstance)
{
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = MAIN_WND_CLASS;
    
    if (!RegisterClassEx(&wc)) {
        return nullptr;
    }

    return CreateWindowEx(
        0,
        MAIN_WND_CLASS,
        L"NetSpeedMonitor",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        HWND_MESSAGE,  // 消息专用窗口
        nullptr,
        hInstance,
        nullptr
    );
}

// 单实例检查
HANDLE CheckSingleInstance()
{
    HANDLE hMutex = CreateMutex(nullptr, TRUE, L"NetSpeedMonitor_SingleInstance_Mutex");
    
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // 已有实例在运行
        if (hMutex) {
            CloseHandle(hMutex);
        }
        
        // 尝试找到已存在的窗口并显示
        HWND hwndExist = FindWindow(MAIN_WND_CLASS, nullptr);
        if (hwndExist) {
            // 发送消息显示浮窗
            PostMessage(hwndExist, WM_COMMAND, ID_MENU_SHOW, 0);
        }
        
        return nullptr;
    }
    
    return hMutex;
}

// 创建默认图标（当没有图标资源时使用）
HICON CreateDefaultIcon()
{
    // 尝试加载资源图标
    HICON hIcon = LoadIcon(g_hInstance, MAKEINTRESOURCE(IDI_ICON1));
    
    if (!hIcon) {
        // 使用系统默认图标
        hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    }
    
    return hIcon;
}

// 程序入口
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // 未使用的参数
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    g_hInstance = hInstance;

    // 单实例检查
    HANDLE hMutex = CheckSingleInstance();
    if (!hMutex) {
        return 0;
    }

    // 初始化通用控件
    INITCOMMONCONTROLSEX icc = {0};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    // 创建主窗口（隐藏）
    g_hwndMain = CreateMainWindow(hInstance);
    if (!g_hwndMain) {
        CloseHandle(hMutex);
        return -1;
    }

    // 创建浮窗
    if (!g_floatWnd.Create(hInstance)) {
        CloseHandle(hMutex);
        return -1;
    }

    // 创建托盘图标
    HICON hIcon = CreateDefaultIcon();
    if (!g_trayIcon.Create(g_hwndMain, hIcon, L"网速监控 - 加载中...")) {
        CloseHandle(hMutex);
        return -1;
    }

    // 首次采样（初始化）
    g_netMonitor.GetSpeed();

    // 启动定时器
    g_timerId = SetTimer(nullptr, 0, UPDATE_INTERVAL, TimerProc);

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 清理
    if (g_timerId) {
        KillTimer(nullptr, g_timerId);
    }
    
    g_trayIcon.Remove();
    
    if (hMutex) {
        CloseHandle(hMutex);
    }

    return static_cast<int>(msg.wParam);
}
