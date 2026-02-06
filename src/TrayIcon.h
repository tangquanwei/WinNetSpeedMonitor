#pragma once

#include <windows.h>
#include <shellapi.h>
#include <string>

// 托盘图标回调消息
#define WM_TRAYICON (WM_USER + 1)

// 菜单命令 ID
#define ID_MENU_TOPMOST     1002
#define ID_MENU_AUTOSTART   1006
#define ID_MENU_EXIT        1007

// 托盘图标类 - 直接在任务栏显示网速
class TrayIcon {
public:
    TrayIcon();
    ~TrayIcon();

    // 创建托盘图标
    bool Create(HWND hwndParent);

    // 更新显示（生成带网速文字的图标）
    void UpdateSpeed(double downloadSpeed, double uploadSpeed);

    // 显示右键菜单
    void ShowContextMenu(HWND hwnd, bool isAutoStart);

    // 删除托盘图标
    void Remove();

    // 静态方法：开机自启动
    static bool SetAutoStart(bool enable);
    static bool IsAutoStartEnabled();

private:
    // 创建带文字的图标
    HICON CreateTextIcon(const wchar_t* line1, const wchar_t* line2);
    
    // 格式化速度（短格式）
    std::wstring FormatSpeedShort(double bytesPerSec);

private:
    NOTIFYICONDATA m_nid;
    bool m_created;
    HICON m_currentIcon;
    HFONT m_font;
};
