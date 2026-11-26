#pragma once
#include <string>
#include <Windows.h>

class Window
{
public:
    static void Init(HINSTANCE hInstance);  // call once from WinMain

    bool Create(const std::wstring& title, int width, int height,int nCmd);
    void Destroy();

    HWND   GetHandle()    const { return m_hwnd; }
    int    GetWidth()     const { return m_width; }
    int    GetHeight()    const { return m_height; }
    bool   ShouldClose()  const { return m_shouldClose; }

    void InputUpdate();   // call every frame to keep window alive
    // R09: true once after the client area changed size (WM_SIZE); width / height = the new size
    bool ConsumeResize(UINT& width, UINT& height);

private:
    static HINSTANCE s_hInstance;

    HWND   m_hwnd = nullptr;
    int    m_width = 0;
    int    m_height = 0;
    bool   m_shouldClose = false;
    bool   m_resized = false;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg,
        WPARAM wp, LPARAM lp);
};