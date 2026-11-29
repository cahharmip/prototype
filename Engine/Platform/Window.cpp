#include "Window.h"
#include "../Core/InputManager.h"
#include "../Library/imgui/imgui.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

HINSTANCE Window::s_hInstance = nullptr;

void Window::Init(HINSTANCE hInstance)
{
    s_hInstance = hInstance;
}

bool Window::Create(const std::wstring& title, int width, int height, int nCmdShow)
{
    m_width = width;
    m_height = height;

    HICON hIcon = NULL;
    WCHAR szExePath[MAX_PATH];
    GetModuleFileName(NULL, szExePath, MAX_PATH);

    if (hIcon == NULL)
    {
        hIcon = ExtractIcon(s_hInstance, szExePath, 0);
    }

    // register window class
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = s_hInstance;
    wc.hIcon = hIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = L"EngineWindow";
    
    if (!RegisterClassEx(&wc)) 
    {
        DWORD dwError = GetLastError();
        if (dwError != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }
    }

    // calculate window size so CLIENT area = width x height
    RECT rect = { 0, 0, width, height};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    m_hwnd = CreateWindowEx(
        0,
        L"EngineWindow",
        title.c_str(),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, 
        nullptr,
        s_hInstance,
        this);   // pass 'this' so WndProc can reach us

    if (!m_hwnd)
    {
        DWORD dwError = GetLastError();
        return false;
    }

    ShowWindow(m_hwnd, nCmdShow);
    UpdateWindow(m_hwnd);

    return true;
}

void Window::Destroy()
{
    InputManager::Get().ReleaseCursor();
    if (m_hwnd)
    {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void Window::InputUpdate()
{
    MSG msg = {};
    bool bGotMsg;
    InputManager::Get().Update();

    while (bGotMsg = PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) //only run when have message in it but run every frame without waiting for the message.
    {
        if (bGotMsg)
        {
            if (msg.message == WM_QUIT)
            {
                m_shouldClose = true;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
}

LRESULT CALLBACK Window::WndProc(HWND hwnd, UINT msg,
    WPARAM wp, LPARAM lp)
{
    // on creation store pointer to our Window object
    if (msg == WM_NCCREATE)
    {
        auto cs = reinterpret_cast<CREATESTRUCT*>(lp);
        auto w = reinterpret_cast<Window*>(cs->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)w);
    }

    // retrieve it on every other message
    auto self = reinterpret_cast<Window*>(
        GetWindowLongPtr(hwnd, GWLP_USERDATA));

    if (ImGui::GetCurrentContext() != nullptr)
    {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;
    }

    switch (msg)
    {
    case WM_SIZE: // R09: the swap chain + targets follow the window (Main.cpp asks ConsumeResize each frame)
        if (self != nullptr && wp != SIZE_MINIMIZED)
        {
            self->m_width = LOWORD(lp);
            self->m_height = HIWORD(lp);
            self->m_resized = true;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    case WM_LBUTTONDOWN:
        InputManager::Get().OnMouseDown(InputManager::MOUSE_LEFT);
        return 0;

    case WM_LBUTTONUP:
        InputManager::Get().OnMouseUp(InputManager::MOUSE_LEFT);
        return 0;

    case WM_LBUTTONDBLCLK:
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)   // ESC closes window
        {
            PostQuitMessage(0);
        }
        InputManager::Get().OnKeyDown(wp);
        return 0;

    case WM_KEYUP:
        InputManager::Get().OnKeyUp(wp);
        return 0;

    case WM_INPUT: // Raw Input: mouse movement (camera) or a game pad report
        InputManager::Get().OnRawInput(reinterpret_cast<HRAWINPUT>(lp));
        break;     // not return: Windows wants DefWindowProc to clean up WM_INPUT

    case WM_INPUT_DEVICE_CHANGE:
        if (wp == GIDC_REMOVAL) InputManager::Get().OnInputDeviceRemoved(reinterpret_cast<HANDLE>(lp));
        return 0;

    case WM_ACTIVATEAPP:
        // the cursor is held only while this is the active app: Alt+Tab / another window frees it, coming back holds it
        if (wp == FALSE) InputManager::Get().OnFocusLost();
        else InputManager::Get().OnFocusGained();
        break;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}
bool Window::ConsumeResize(UINT& width, UINT& height)
{
    if (!m_resized) return false;
    m_resized = false;
    width = (UINT)m_width; height = (UINT)m_height;
    return width > 0 && height > 0;
}
