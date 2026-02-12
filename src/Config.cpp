/**
 * Config.cpp - 配置管理器实现
 */

#include "Config.h"
#include <sstream>

ConfigManager::ConfigManager() {
    // 获取可执行文件所在目录
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    
    // 去掉文件名，保留目录
    std::wstring path(exePath);
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos) {
        path = path.substr(0, pos + 1);
    }
    
    m_configPath = path + L"config.ini";
}

bool ConfigManager::Load() {
    // 检查文件是否存在
    DWORD attr = GetFileAttributesW(m_configPath.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        // 文件不存在，创建默认配置
        return CreateDefault();
    }

    // [Window] 部分
    m_config.windowWidth = ReadInt(L"Window", L"Width", 110);
    m_config.windowHeight = ReadInt(L"Window", L"Height", 40);
    m_config.cornerRadius = ReadInt(L"Window", L"CornerRadius", 8);
    m_config.opacity = ReadInt(L"Window", L"Opacity", 255);

    // [Colors] 部分
    std::wstring colorStr;
    colorStr = ReadString(L"Colors", L"Upload", L"76,175,80");
    m_config.uploadColor = ParseColor(colorStr.c_str(), RGB(76, 175, 80));
    
    colorStr = ReadString(L"Colors", L"Download", L"33,150,243");
    m_config.downloadColor = ParseColor(colorStr.c_str(), RGB(33, 150, 243));
    
    colorStr = ReadString(L"Colors", L"Background", L"32,32,32");
    m_config.backgroundColor = ParseColor(colorStr.c_str(), RGB(32, 32, 32));
    
    colorStr = ReadString(L"Colors", L"Border", L"64,64,64");
    m_config.borderColor = ParseColor(colorStr.c_str(), RGB(64, 64, 64));

    // [Font] 部分
    m_config.fontName = ReadString(L"Font", L"Name", L"Segoe UI");
    m_config.fontSize = ReadInt(L"Font", L"Size", 14);
    m_config.fontSizeSmall = ReadInt(L"Font", L"SizeSmall", 12);

    // [Update] 部分
    m_config.updateInterval = ReadInt(L"Update", L"Interval", 1000);
    if (m_config.updateInterval < 100) m_config.updateInterval = 100;  // 最小100ms
    if (m_config.updateInterval > 10000) m_config.updateInterval = 10000;  // 最大10秒

    // [Position] 部分
    std::wstring mode = ReadString(L"Position", L"Mode", L"auto");
    m_config.autoPosition = (mode == L"auto" || mode == L"Auto" || mode == L"AUTO");
    m_config.offsetX = ReadInt(L"Position", L"OffsetX", 5);
    m_config.offsetY = ReadInt(L"Position", L"OffsetY", 0);
    m_config.manualX = ReadInt(L"Position", L"ManualX", 0);
    m_config.manualY = ReadInt(L"Position", L"ManualY", 0);

    // [Display] 部分
    m_config.showUpload = ReadInt(L"Display", L"ShowUpload", 1) != 0;
    m_config.showDownload = ReadInt(L"Display", L"ShowDownload", 1) != 0;
    m_config.uploadPrefix = ReadString(L"Display", L"UploadPrefix", L"↑");
    m_config.downloadPrefix = ReadString(L"Display", L"DownloadPrefix", L"↓");

    // [Taskbar] 部分
    m_config.embedInTaskbar = ReadInt(L"Taskbar", L"Embed", 1) != 0;

    return true;
}

bool ConfigManager::Save() {
    // [Window] 部分
    WriteInt(L"Window", L"Width", m_config.windowWidth);
    WriteInt(L"Window", L"Height", m_config.windowHeight);
    WriteInt(L"Window", L"CornerRadius", m_config.cornerRadius);
    WriteInt(L"Window", L"Opacity", m_config.opacity);

    // [Colors] 部分
    WriteString(L"Colors", L"Upload", ColorToString(m_config.uploadColor).c_str());
    WriteString(L"Colors", L"Download", ColorToString(m_config.downloadColor).c_str());
    WriteString(L"Colors", L"Background", ColorToString(m_config.backgroundColor).c_str());
    WriteString(L"Colors", L"Border", ColorToString(m_config.borderColor).c_str());

    // [Font] 部分
    WriteString(L"Font", L"Name", m_config.fontName.c_str());
    WriteInt(L"Font", L"Size", m_config.fontSize);
    WriteInt(L"Font", L"SizeSmall", m_config.fontSizeSmall);

    // [Update] 部分
    WriteInt(L"Update", L"Interval", m_config.updateInterval);

    // [Position] 部分
    WriteString(L"Position", L"Mode", m_config.autoPosition ? L"auto" : L"manual");
    WriteInt(L"Position", L"OffsetX", m_config.offsetX);
    WriteInt(L"Position", L"OffsetY", m_config.offsetY);
    WriteInt(L"Position", L"ManualX", m_config.manualX);
    WriteInt(L"Position", L"ManualY", m_config.manualY);

    // [Display] 部分
    WriteInt(L"Display", L"ShowUpload", m_config.showUpload ? 1 : 0);
    WriteInt(L"Display", L"ShowDownload", m_config.showDownload ? 1 : 0);
    WriteString(L"Display", L"UploadPrefix", m_config.uploadPrefix.c_str());
    WriteString(L"Display", L"DownloadPrefix", m_config.downloadPrefix.c_str());

    // [Taskbar] 部分
    WriteInt(L"Taskbar", L"Embed", m_config.embedInTaskbar ? 1 : 0);

    return true;
}

bool ConfigManager::CreateDefault() {
    // 设置默认值（已在结构体中初始化）
    m_config = AppConfig();
    
    // 保存默认配置
    return Save();
}

void ConfigManager::SetManualPosition(int x, int y) {
    m_config.autoPosition = false;
    m_config.manualX = x;
    m_config.manualY = y;
    Save();
}

COLORREF ConfigManager::ParseColor(const wchar_t* str, COLORREF defaultColor) {
    int r = 0, g = 0, b = 0;
    if (swscanf_s(str, L"%d,%d,%d", &r, &g, &b) == 3) {
        // 限制范围
        r = max(0, min(255, r));
        g = max(0, min(255, g));
        b = max(0, min(255, b));
        return RGB(r, g, b);
    }
    return defaultColor;
}

std::wstring ConfigManager::ColorToString(COLORREF color) {
    wchar_t buf[32];
    swprintf_s(buf, L"%d,%d,%d", GetRValue(color), GetGValue(color), GetBValue(color));
    return buf;
}

std::wstring ConfigManager::ReadString(const wchar_t* section, const wchar_t* key, const wchar_t* defaultVal) {
    wchar_t buf[256];
    GetPrivateProfileStringW(section, key, defaultVal, buf, 256, m_configPath.c_str());
    return buf;
}

int ConfigManager::ReadInt(const wchar_t* section, const wchar_t* key, int defaultVal) {
    return GetPrivateProfileIntW(section, key, defaultVal, m_configPath.c_str());
}

void ConfigManager::WriteString(const wchar_t* section, const wchar_t* key, const wchar_t* value) {
    WritePrivateProfileStringW(section, key, value, m_configPath.c_str());
}

void ConfigManager::WriteInt(const wchar_t* section, const wchar_t* key, int value) {
    wchar_t buf[32];
    swprintf_s(buf, L"%d", value);
    WritePrivateProfileStringW(section, key, buf, m_configPath.c_str());
}

// 开机自启相关
static const wchar_t* AUTOSTART_REG_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* AUTOSTART_VALUE_NAME = L"NetSpeedMonitor";

bool ConfigManager::IsAutoStartEnabled() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    
    wchar_t value[MAX_PATH];
    DWORD size = sizeof(value);
    DWORD type;
    bool exists = (RegQueryValueExW(hKey, AUTOSTART_VALUE_NAME, nullptr, &type, 
                                    (LPBYTE)value, &size) == ERROR_SUCCESS);
    RegCloseKey(hKey);
    
    return exists;
}

void ConfigManager::SetAutoStart(bool enable) {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_REG_KEY, 0, KEY_WRITE, &hKey) != ERROR_SUCCESS) {
        return;
    }
    
    if (enable) {
        // 获取当前 EXE 路径
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        
        // 写入注册表
        RegSetValueExW(hKey, AUTOSTART_VALUE_NAME, 0, REG_SZ, 
                      (const BYTE*)exePath, (DWORD)((wcslen(exePath) + 1) * sizeof(wchar_t)));
    } else {
        // 删除注册表项
        RegDeleteValueW(hKey, AUTOSTART_VALUE_NAME);
    }
    
    RegCloseKey(hKey);
    m_config.autoStart = enable;
}
