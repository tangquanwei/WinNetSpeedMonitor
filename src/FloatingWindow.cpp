#include "FloatingWindow.h"
#include "NetworkMonitor.h"
#include "resource.h"
#include <windowsx.h>

// 窗口类名
static const wchar_t* WINDOW_CLASS_NAME = L"NetSpeedMonitorFloatWnd";

// 自定义消息
#define WM_TRAYICON (WM_USER + 1)
#define WM_UPDATE_SPEED (WM_USER + 2)

FloatingWindow::FloatingWindow()
    : m_hwnd(nullptr)
    , m_hInstance(nullptr)
    , m_width(130)
    , m_height(52)
    , m_opacity(230)
    , m_topmost(true)
    , m_dragging(false)
    , m_lastDownload(0)
    , m_lastUpload(0)
    , m_gdiplusToken(0)
{
    m_dragStart = {0, 0};
}

FloatingWindow::~FloatingWindow()
{
    if (m_gdiplusToken) {
        Gdiplus::GdiplusShutdown(m_gdiplusToken);
    }
    
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
    }
}

bool FloatingWindow::Create(HINSTANCE hInstance)
{
    m_hInstance = hInstance;

    // 初始化 GDI+
    Gdiplus::GdiplusStartup(&m_gdiplusToken, &m_gdiplusStartupInput, nullptr);

    // 注册窗口类
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = WINDOW_CLASS_NAME;
    
    if (!RegisterClassEx(&wc)) {
        return false;
    }

    // 获取屏幕尺寸，默认放在右下角
    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    int posX = screenWidth - m_width - 20;
    int posY = screenHeight - m_height - 80;  // 留出任务栏空间

    // 创建分层窗口
    m_hwnd = CreateWindowEx(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        WINDOW_CLASS_NAME,
        L"Net Speed Monitor",
        WS_POPUP,
        posX, posY, m_width, m_height,
        nullptr, nullptr, hInstance, this
    );

    if (!m_hwnd) {
        return false;
    }

    // 加载保存的位置
    LoadPosition();

    // 初始绘制
    Draw(0, 0);

    // 显示窗口
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);

    return true;
}

void FloatingWindow::UpdateDisplay(double downloadSpeed, double uploadSpeed)
{
    if (m_hwnd && IsWindowVisible(m_hwnd)) {
        m_lastDownload = downloadSpeed;
        m_lastUpload = uploadSpeed;
        Draw(downloadSpeed, uploadSpeed);
    }
}

void FloatingWindow::Draw(double downloadSpeed, double uploadSpeed)
{
    if (!m_hwnd) return;

    // 创建兼容 DC 和位图
    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    
    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = m_width;
    bmi.bmiHeader.biHeight = -m_height;  // 负值表示从上到下
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(memDC, hBitmap);

    // 使用 GDI+ 绘制
    Gdiplus::Graphics graphics(memDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    // 清除背景（透明）
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));

    // 绘制圆角矩形背景
    Gdiplus::GraphicsPath path;
    CreateRoundRectPath(path, 0, 0, m_width - 1, m_height - 1, 8);
    
    Gdiplus::SolidBrush bgBrush(Gdiplus::Color(200, 30, 30, 35));
    graphics.FillPath(&bgBrush, &path);
    
    // 绘制边框
    Gdiplus::Pen borderPen(Gdiplus::Color(100, 100, 100, 120), 1);
    graphics.DrawPath(&borderPen, &path);

    // 设置字体
    Gdiplus::FontFamily fontFamily(L"Microsoft YaHei UI");
    Gdiplus::Font font(&fontFamily, 11, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font symbolFont(&fontFamily, 12, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    
    // 格式化速度文本
    std::wstring uploadStr = NetworkMonitor::FormatSpeed(uploadSpeed);
    std::wstring downloadStr = NetworkMonitor::FormatSpeed(downloadSpeed);

    // 绘制上传速度（绿色箭头）
    Gdiplus::SolidBrush greenBrush(Gdiplus::Color(255, 76, 175, 80));
    Gdiplus::SolidBrush whiteBrush(Gdiplus::Color(255, 240, 240, 240));
    
    graphics.DrawString(L"▲", -1, &symbolFont, Gdiplus::PointF(10, 8), &greenBrush);
    graphics.DrawString(uploadStr.c_str(), -1, &font, Gdiplus::PointF(28, 10), &whiteBrush);

    // 绘制下载速度（蓝色箭头）
    Gdiplus::SolidBrush blueBrush(Gdiplus::Color(255, 33, 150, 243));
    
    graphics.DrawString(L"▼", -1, &symbolFont, Gdiplus::PointF(10, 28), &blueBrush);
    graphics.DrawString(downloadStr.c_str(), -1, &font, Gdiplus::PointF(28, 30), &whiteBrush);

    // 更新分层窗口
    POINT ptSrc = {0, 0};
    SIZE sizeWnd = {m_width, m_height};
    BLENDFUNCTION blend = {0};
    blend.BlendOp = AC_SRC_OVER;
    blend.BlendFlags = 0;
    blend.SourceConstantAlpha = m_opacity;
    blend.AlphaFormat = AC_SRC_ALPHA;

    POINT ptDst;
    RECT rc;
    GetWindowRect(m_hwnd, &rc);
    ptDst.x = rc.left;
    ptDst.y = rc.top;

    UpdateLayeredWindow(m_hwnd, screenDC, &ptDst, &sizeWnd, memDC, &ptSrc, 0, &blend, ULW_ALPHA);

    // 清理
    SelectObject(memDC, hOldBitmap);
    DeleteObject(hBitmap);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
}

void FloatingWindow::CreateRoundRectPath(Gdiplus::GraphicsPath& path, int x, int y, int width, int height, int radius)
{
    path.Reset();
    
    int diameter = radius * 2;
    
    // 左上角
    path.AddArc(x, y, diameter, diameter, 180, 90);
    // 上边
    path.AddLine(x + radius, y, x + width - radius, y);
    // 右上角
    path.AddArc(x + width - diameter, y, diameter, diameter, 270, 90);
    // 右边
    path.AddLine(x + width, y + radius, x + width, y + height - radius);
    // 右下角
    path.AddArc(x + width - diameter, y + height - diameter, diameter, diameter, 0, 90);
    // 下边
    path.AddLine(x + width - radius, y + height, x + radius, y + height);
    // 左下角
    path.AddArc(x, y + height - diameter, diameter, diameter, 90, 90);
    // 左边
    path.AddLine(x, y + height - radius, x, y + radius);
    
    path.CloseFigure();
}

void FloatingWindow::Show(bool visible)
{
    if (m_hwnd) {
        ShowWindow(m_hwnd, visible ? SW_SHOW : SW_HIDE);
        if (visible) {
            Draw(m_lastDownload, m_lastUpload);
        }
    }
}

bool FloatingWindow::IsVisible() const
{
    return m_hwnd && IsWindowVisible(m_hwnd);
}

void FloatingWindow::SetTopmost(bool topmost)
{
    m_topmost = topmost;
    if (m_hwnd) {
        SetWindowPos(m_hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    }
}

bool FloatingWindow::IsTopmost() const
{
    return m_topmost;
}

void FloatingWindow::SetOpacity(BYTE opacity)
{
    m_opacity = opacity;
    if (m_hwnd) {
        Draw(m_lastDownload, m_lastUpload);
    }
}

BYTE FloatingWindow::GetOpacity() const
{
    return m_opacity;
}

void FloatingWindow::SavePosition()
{
    if (!m_hwnd) return;
    
    RECT rc;
    GetWindowRect(m_hwnd, &rc);
    
    HKEY hKey;
    if (RegCreateKeyEx(HKEY_CURRENT_USER, L"SOFTWARE\\NetSpeedMonitor", 0, nullptr,
                       REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueEx(hKey, L"PosX", 0, REG_DWORD, (BYTE*)&rc.left, sizeof(DWORD));
        RegSetValueEx(hKey, L"PosY", 0, REG_DWORD, (BYTE*)&rc.top, sizeof(DWORD));
        RegCloseKey(hKey);
    }
}

void FloatingWindow::LoadPosition()
{
    if (!m_hwnd) return;
    
    HKEY hKey;
    if (RegOpenKeyEx(HKEY_CURRENT_USER, L"SOFTWARE\\NetSpeedMonitor", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD posX = 0, posY = 0;
        DWORD size = sizeof(DWORD);
        
        if (RegQueryValueEx(hKey, L"PosX", nullptr, nullptr, (BYTE*)&posX, &size) == ERROR_SUCCESS &&
            RegQueryValueEx(hKey, L"PosY", nullptr, nullptr, (BYTE*)&posY, &size) == ERROR_SUCCESS) {
            
            // 确保窗口在屏幕范围内
            int screenWidth = GetSystemMetrics(SM_CXSCREEN);
            int screenHeight = GetSystemMetrics(SM_CYSCREEN);
            
            if ((int)posX >= 0 && (int)posX < screenWidth - 50 &&
                (int)posY >= 0 && (int)posY < screenHeight - 50) {
                SetWindowPos(m_hwnd, nullptr, posX, posY, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
            }
        }
        RegCloseKey(hKey);
    }
}

LRESULT CALLBACK FloatingWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    FloatingWindow* pThis = nullptr;
    
    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
        pThis = reinterpret_cast<FloatingWindow*>(cs->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    } else {
        pThis = reinterpret_cast<FloatingWindow*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    }

    switch (msg) {
    case WM_LBUTTONDOWN:
        // 开始拖拽
        if (pThis) {
            pThis->m_dragging = true;
            pThis->m_dragStart.x = GET_X_LPARAM(lParam);
            pThis->m_dragStart.y = GET_Y_LPARAM(lParam);
            SetCapture(hwnd);
        }
        return 0;

    case WM_MOUSEMOVE:
        if (pThis && pThis->m_dragging) {
            RECT rc;
            GetWindowRect(hwnd, &rc);
            
            int dx = GET_X_LPARAM(lParam) - pThis->m_dragStart.x;
            int dy = GET_Y_LPARAM(lParam) - pThis->m_dragStart.y;
            
            SetWindowPos(hwnd, nullptr, rc.left + dx, rc.top + dy, 0, 0, 
                        SWP_NOZORDER | SWP_NOSIZE);
        }
        return 0;

    case WM_LBUTTONUP:
        if (pThis && pThis->m_dragging) {
            pThis->m_dragging = false;
            ReleaseCapture();
            pThis->SavePosition();
        }
        return 0;

    case WM_RBUTTONUP:
        // 右键菜单由主程序处理
        PostMessage(GetParent(hwnd) ? GetParent(hwnd) : hwnd, WM_CONTEXTMENU, (WPARAM)hwnd, lParam);
        return 0;

    case WM_DESTROY:
        return 0;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
}
