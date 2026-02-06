#pragma once

#include <windows.h>
#include <iphlpapi.h>
#include <string>

#pragma comment(lib, "iphlpapi.lib")

// 网速信息结构
struct SpeedInfo {
    double downloadSpeed;  // 下载速度 (bytes/s)
    double uploadSpeed;    // 上传速度 (bytes/s)
};

// 网络监控类
class NetworkMonitor {
public:
    NetworkMonitor();
    ~NetworkMonitor();

    // 获取当前网速
    SpeedInfo GetSpeed();

    // 格式化速度为字符串
    static std::wstring FormatSpeed(double bytesPerSec);

private:
    ULONG64 m_lastBytesRecv;
    ULONG64 m_lastBytesSent;
    ULONGLONG m_lastTickCount;
    bool m_initialized;
};
