#include "TrayIcon.h"
#include <sstream>
#include <iomanip>

TrayIcon::TrayIcon()
    : m_created(false)
    , m_currentIcon(nullptr)
    , m_font(nullptr)
{
    ZeroMemory(&m_nid, sizeof(m_nid));
    
    // 创建用于绘制的字体 - 使用更大的字体
    LOGFONT lf = {0};
    lf.lfHeight = -11;  // 稍大的字体
    lf.lfWeight = FW_BOLD;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, L"Arial");
    m_font = CreateFontIndirect(&lf);
}

TrayIcon::~TrayIcon()
{
    Remove();
    
    if (m_currentIcon) {
        DestroyIcon(m_currentIcon);
        m_currentIcon = nullptr;
    }
    
    if (m_font) {
        DeleteObject(m_font);
        m_font = nullptr;
    }
}

bool TrayIcon::Create(HWND hwndParent)
{
    if (m_created) {
        Remove();
    }

    // 创建初始图标
    m_currentIcon = CreateTextIcon(L"--", L"--");

    m_nid.cbSize = sizeof(NOTIFYICONDATA);
    m_nid.hWnd = hwndParent;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAYICON;
    m_nid.hIcon = m_currentIcon;
    wcscpy_s(m_nid.szTip, L"网速监控 - 加载中...");

    m_created = Shell_NotifyIcon(NIM_ADD, &m_nid);
    
    if (m_created) {
        m_nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIcon(NIM_SETVERSION, &m_nid);
    }

    return m_created;
}

std::wstring TrayIcon::FormatSpeedShort(double bytesPerSec)
{
    std::wstringstream ss;
    ss << std::fixed;
    
    if (bytesPerSec < 0) bytesPerSec = 0;
    
    if (bytesPerSec < 1024.0) {
        ss << std::setprecision(0) << bytesPerSec << L"B";
    }
    else if (bytesPerSec < 1024.0 * 1024.0) {
        double kb = bytesPerSec / 1024.0;
        if (kb < 10) {
            ss << std::setprecision(1) << kb << L"K";
        } else if (kb < 100) {
            ss << std::setprecision(0) << kb << L"K";
        } else {
            ss << std::setprecision(0) << kb << L"K";
        }
    }
    else if (bytesPerSec < 1024.0 * 1024.0 * 1024.0) {
        double mb = bytesPerSec / (1024.0 * 1024.0);
        if (mb < 10) {
            ss << std::setprecision(1) << mb << L"M";
        } else {
            ss << std::setprecision(0) << mb << L"M";
        }
    }
    else {
        double gb = bytesPerSec / (1024.0 * 1024.0 * 1024.0);
        ss << std::setprecision(1) << gb << L"G";
    }
    
    return ss.str();
}

HICON TrayIcon::CreateTextIcon(const wchar_t* line1, const wchar_t* line2)
{
    // 使用系统推荐的小图标大小 (通常是 16x16 或更大)
    const int size = GetSystemMetrics(SM_CXSMICON);  // 获取系统小图标大小
    const int iconSize = max(size, 20);  // 至少 20x20
    
    // 创建设备上下文和位图
    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    
    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = iconSize;
    bmi.bmiHeader.biHeight = -iconSize;  // 从上到下
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    
    void* bits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(memDC, hBitmap);
    
    // 填充透明背景
    BYTE* pixels = (BYTE*)bits;
    for (int i = 0; i < iconSize * iconSize; i++) {
        pixels[i * 4 + 0] = 0;    // B
        pixels[i * 4 + 1] = 0;    // G
        pixels[i * 4 + 2] = 0;    // R
        pixels[i * 4 + 3] = 0;    // A (透明)
    }
    
    // 设置字体和颜色
    HFONT hOldFont = (HFONT)SelectObject(memDC, m_font);
    SetBkMode(memDC, TRANSPARENT);
    
    // 绘制上传速度（绿色）- 上半部分
    SetTextColor(memDC, RGB(50, 205, 50));  // 亮绿色
    RECT rcUp = {0, 0, iconSize, iconSize / 2};
    DrawTextW(memDC, line1, -1, &rcUp, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    
    // 绘制下载速度（青色）- 下半部分
    SetTextColor(memDC, RGB(0, 191, 255));  // 深天蓝
    RECT rcDown = {0, iconSize / 2, iconSize, iconSize};
    DrawTextW(memDC, line2, -1, &rcDown, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    
    SelectObject(memDC, hOldFont);
    
    // 手动设置 Alpha 通道（让有颜色的像素不透明）
    for (int i = 0; i < iconSize * iconSize; i++) {
        if (pixels[i * 4 + 0] != 0 || pixels[i * 4 + 1] != 0 || pixels[i * 4 + 2] != 0) {
            pixels[i * 4 + 3] = 255;  // 不透明
        }
    }
    
    // 创建掩码位图
    HBITMAP hMask = CreateBitmap(iconSize, iconSize, 1, 1, nullptr);
    HDC maskDC = CreateCompatibleDC(screenDC);
    HBITMAP hOldMask = (HBITMAP)SelectObject(maskDC, hMask);
    
    // 设置掩码（透明区域为白色，不透明区域为黑色）
    for (int y = 0; y < iconSize; y++) {
        for (int x = 0; x < iconSize; x++) {
            int idx = (y * iconSize + x) * 4;
            if (pixels[idx + 3] == 0) {
                SetPixel(maskDC, x, y, RGB(255, 255, 255));  // 透明
            } else {
                SetPixel(maskDC, x, y, RGB(0, 0, 0));  // 不透明
            }
        }
    }
    
    SelectObject(maskDC, hOldMask);
    DeleteDC(maskDC);
    
    SelectObject(memDC, hOldBitmap);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
    
    // 创建图标
    ICONINFO iconInfo = {0};
    iconInfo.fIcon = TRUE;
    iconInfo.hbmMask = hMask;
    iconInfo.hbmColor = hBitmap;
    
    HICON hIcon = CreateIconIndirect(&iconInfo);
    
    // 清理
    DeleteObject(hBitmap);
    DeleteObject(hMask);
    
    return hIcon;
}

void TrayIcon::UpdateSpeed(double downloadSpeed, double uploadSpeed)
{
    if (!m_created) return;
    
    // 格式化速度
    std::wstring upStr = FormatSpeedShort(uploadSpeed);
    std::wstring downStr = FormatSpeedShort(downloadSpeed);
    
    // 销毁旧图标
    if (m_currentIcon) {
        DestroyIcon(m_currentIcon);
    }
    
    // 创建新图标
    m_currentIcon = CreateTextIcon(upStr.c_str(), downStr.c_str());
    
    // 更新托盘图标
    m_nid.hIcon = m_currentIcon;
    m_nid.uFlags = NIF_ICON | NIF_TIP;
    
    // 更新提示文本（鼠标悬停时显示详细信息）
    std::wstringstream ss;
    ss << L"网速监控\n";
    ss << L"↓ " << std::fixed << std::setprecision(2) << (downloadSpeed / 1024.0 / 1024.0) << L" MB/s\n";
    ss << L"↑ " << std::fixed << std::setprecision(2) << (uploadSpeed / 1024.0 / 1024.0) << L" MB/s";
    wcscpy_s(m_nid.szTip, ss.str().c_str());
    
    Shell_NotifyIcon(NIM_MODIFY, &m_nid);
}

void TrayIcon::ShowContextMenu(HWND hwnd, bool isAutoStart)
{
    HMENU hMenu = CreatePopupMenu();
    
    // 开机自启动
    AppendMenu(hMenu, MF_STRING | (isAutoStart ? MF_CHECKED : 0), ID_MENU_AUTOSTART, L"开机自动启动");
    
    AppendMenu(hMenu, MF_SEPARATOR, 0, nullptr);
    
    // 退出
    AppendMenu(hMenu, MF_STRING, ID_MENU_EXIT, L"退出");

    // 显示菜单
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessage(hwnd, WM_NULL, 0, 0);

    DestroyMenu(hMenu);
}

void TrayIcon::Remove()
{
    if (m_created) {
        Shell_NotifyIcon(NIM_DELETE, &m_nid);
        m_created = false;
    }
}

bool TrayIcon::SetAutoStart(bool enable)
{
    HKEY hKey;
    LONG result = RegOpenKeyEx(
        HKEY_CURRENT_USER,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
        0, KEY_WRITE, &hKey
    );
    
    if (result != ERROR_SUCCESS) {
        return false;
    }

    const wchar_t* valueName = L"NetSpeedMonitor";

    if (enable) {
        wchar_t exePath[MAX_PATH];
        GetModuleFileName(nullptr, exePath, MAX_PATH);
        result = RegSetValueEx(hKey, valueName, 0, REG_SZ,
            reinterpret_cast<BYTE*>(exePath), 
            static_cast<DWORD>((wcslen(exePath) + 1) * sizeof(wchar_t)));
    } else {
        result = RegDeleteValue(hKey, valueName);
        if (result == ERROR_FILE_NOT_FOUND) {
            result = ERROR_SUCCESS;
        }
    }

    RegCloseKey(hKey);
    return result == ERROR_SUCCESS;
}

bool TrayIcon::IsAutoStartEnabled()
{
    HKEY hKey;
    LONG result = RegOpenKeyEx(
        HKEY_CURRENT_USER,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
        0, KEY_READ, &hKey
    );
    
    if (result != ERROR_SUCCESS) {
        return false;
    }

    wchar_t value[MAX_PATH];
    DWORD size = sizeof(value);
    DWORD type;
    
    result = RegQueryValueEx(hKey, L"NetSpeedMonitor", nullptr, &type, 
                            reinterpret_cast<BYTE*>(value), &size);
    
    RegCloseKey(hKey);
    
    return result == ERROR_SUCCESS && type == REG_SZ;
}
