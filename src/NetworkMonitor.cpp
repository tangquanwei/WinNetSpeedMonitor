#include "NetworkMonitor.h"
#include <sstream>
#include <iomanip>
#include <vector>

NetworkMonitor::NetworkMonitor()
    : m_lastBytesRecv(0)
    , m_lastBytesSent(0)
    , m_lastTickCount(0)
    , m_initialized(false)
{
}

NetworkMonitor::~NetworkMonitor()
{
}

SpeedInfo NetworkMonitor::GetSpeed()
{
    SpeedInfo speed = {0.0, 0.0};
    
    // 使用 GetIfTable (兼容性更好)
    DWORD dwSize = 0;
    
    // 首先获取需要的缓冲区大小
    if (GetIfTable(nullptr, &dwSize, FALSE) != ERROR_INSUFFICIENT_BUFFER) {
        return speed;
    }
    
    std::vector<BYTE> buffer(dwSize);
    PMIB_IFTABLE pIfTable = reinterpret_cast<PMIB_IFTABLE>(buffer.data());
    
    if (GetIfTable(pIfTable, &dwSize, FALSE) != NO_ERROR) {
        return speed;
    }

    ULONG64 totalBytesRecv = 0;
    ULONG64 totalBytesSent = 0;

    for (DWORD i = 0; i < pIfTable->dwNumEntries; i++) {
        MIB_IFROW& row = pIfTable->table[i];
        
        // 过滤：只统计活动的网卡，排除回环接口
        if (row.dwOperStatus == MIB_IF_OPER_STATUS_OPERATIONAL &&
            row.dwType != MIB_IF_TYPE_LOOPBACK) {
            
            totalBytesRecv += row.dwInOctets;
            totalBytesSent += row.dwOutOctets;
        }
    }

    ULONGLONG currentTick = GetTickCount64();
    
    if (m_initialized && m_lastTickCount > 0) {
        double elapsed = (currentTick - m_lastTickCount) / 1000.0;
        
        if (elapsed > 0) {
            // 处理计数器溢出的情况
            if (totalBytesRecv >= m_lastBytesRecv) {
                speed.downloadSpeed = (totalBytesRecv - m_lastBytesRecv) / elapsed;
            }
            if (totalBytesSent >= m_lastBytesSent) {
                speed.uploadSpeed = (totalBytesSent - m_lastBytesSent) / elapsed;
            }
        }
    }

    m_lastBytesRecv = totalBytesRecv;
    m_lastBytesSent = totalBytesSent;
    m_lastTickCount = currentTick;
    m_initialized = true;

    return speed;
}

std::wstring NetworkMonitor::FormatSpeed(double bytesPerSec)
{
    std::wstringstream ss;
    ss << std::fixed;
    
    if (bytesPerSec < 0) {
        bytesPerSec = 0;
    }
    
    if (bytesPerSec < 1024.0) {
        ss << std::setprecision(0) << bytesPerSec << L" B/s";
    }
    else if (bytesPerSec < 1024.0 * 1024.0) {
        ss << std::setprecision(1) << (bytesPerSec / 1024.0) << L" KB/s";
    }
    else if (bytesPerSec < 1024.0 * 1024.0 * 1024.0) {
        ss << std::setprecision(2) << (bytesPerSec / (1024.0 * 1024.0)) << L" MB/s";
    }
    else {
        ss << std::setprecision(2) << (bytesPerSec / (1024.0 * 1024.0 * 1024.0)) << L" GB/s";
    }
    
    return ss.str();
}
