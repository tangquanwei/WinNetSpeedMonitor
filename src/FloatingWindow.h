#pragma once

// GDI+ 需要这些定义
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <objidl.h>  // IStream for GDI+
#include <gdiplus.h>
#include <string>

#pragma comment(lib, "gdiplus.lib")

// 浮窗类
class FloatingWindow {
public:
    FloatingWindow();
    ~FloatingWindow();

    // 创建窗口
    bool Create(HINSTANCE hInstance);

    // 更新显示
    void UpdateDisplay(double downloadSpeed, double uploadSpeed);

    // 显示/隐藏窗口
    void Show(bool visible = true);
    bool IsVisible() const;

    // 设置置顶
    void SetTopmost(bool topmost);
    bool IsTopmost() const;

    // 设置透明度 (0-255)
    void SetOpacity(BYTE opacity);
    BYTE GetOpacity() const;

    // 获取窗口句柄
    HWND GetHwnd() const { return m_hwnd; }

    // 窗口过程
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    // 绘制窗口内容
    void Draw(double downloadSpeed, double uploadSpeed);
    
    // 创建圆角矩形路径
    void CreateRoundRectPath(Gdiplus::GraphicsPath& path, int x, int y, int width, int height, int radius);

    // 保存窗口位置
    void SavePosition();
    void LoadPosition();

private:
    HWND m_hwnd;
    HINSTANCE m_hInstance;
    int m_width;
    int m_height;
    BYTE m_opacity;
    bool m_topmost;
    bool m_dragging;
    POINT m_dragStart;

    double m_lastDownload;
    double m_lastUpload;

    // GDI+ 相关
    Gdiplus::GdiplusStartupInput m_gdiplusStartupInput;
    ULONG_PTR m_gdiplusToken;
};
