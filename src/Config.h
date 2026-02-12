/**
 * Config.h - 配置管理器
 * 从INI文件读取和保存配置
 */

#pragma once

#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00

#include <windows.h>
#include <string>
#include <shlobj.h>

// 配置结构体
struct AppConfig {
    // 窗口设置
    int windowWidth = 110;
    int windowHeight = 40;
    int cornerRadius = 8;
    int opacity = 255;

    // 颜色设置 (RGB)
    COLORREF uploadColor = RGB(76, 175, 80);      // 绿色
    COLORREF downloadColor = RGB(33, 150, 243);   // 蓝色
    COLORREF backgroundColor = RGB(32, 32, 32);   // 深灰
    COLORREF borderColor = RGB(64, 64, 64);       // 边框

    // 字体设置
    std::wstring fontName = L"Segoe UI";
    int fontSize = 14;
    int fontSizeSmall = 12;

    // 更新设置
    int updateInterval = 1000;  // 毫秒

    // 位置设置
    bool autoPosition = true;   // 自动定位
    int offsetX = 5;            // 距托盘区X偏移
    int offsetY = 0;            // Y偏移
    int manualX = 0;            // 手动X坐标
    int manualY = 0;            // 手动Y坐标

    // 显示设置
    bool showUpload = true;
    bool showDownload = true;
    std::wstring uploadPrefix = L"↑";
    std::wstring downloadPrefix = L"↓";

    // 嵌入任务栏设置
    bool embedInTaskbar = true;  // true=嵌入任务栏, false=浮动窗口

    // 启动设置
    bool autoStart = false;     // 开机自启
};

class ConfigManager {
public:
    ConfigManager();
    ~ConfigManager() = default;

    // 加载配置
    bool Load();
    
    // 保存配置
    bool Save();
    
    // 创建默认配置文件
    bool CreateDefault();
    
    // 获取配置
    const AppConfig& GetConfig() const { return m_config; }
    AppConfig& GetConfig() { return m_config; }
    
    // 获取配置文件路径
    const std::wstring& GetConfigPath() const { return m_configPath; }

    // 更新窗口位置（用于保存拖动后的位置）
    void SetManualPosition(int x, int y);

    // 开机自启管理
    bool IsAutoStartEnabled();
    void SetAutoStart(bool enable);

private:
    // 解析颜色字符串 "R,G,B" -> COLORREF
    COLORREF ParseColor(const wchar_t* str, COLORREF defaultColor);
    
    // 颜色转字符串
    std::wstring ColorToString(COLORREF color);
    
    // 读取字符串
    std::wstring ReadString(const wchar_t* section, const wchar_t* key, const wchar_t* defaultVal);
    
    // 读取整数
    int ReadInt(const wchar_t* section, const wchar_t* key, int defaultVal);
    
    // 写入字符串
    void WriteString(const wchar_t* section, const wchar_t* key, const wchar_t* value);
    
    // 写入整数
    void WriteInt(const wchar_t* section, const wchar_t* key, int value);

private:
    AppConfig m_config;
    std::wstring m_configPath;
};
