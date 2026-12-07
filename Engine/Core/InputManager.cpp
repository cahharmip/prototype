#include "InputManager.h"

void InputManager::Init(HWND hwnd)
{
    m_hwnd = hwnd;
    m_pad.Register(hwnd);
    if (Headless::Active()) return;

    const RAWINPUTDEVICE mouse = { 0x01, 0x02, 0, hwnd };
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(RAWINPUTDEVICE)))
        Debug::Log(L"Input: RegisterRawInputDevices (mouse) failed, error " + std::to_wstring(GetLastError()) + L"\n");
}

void InputManager::Update()
{
    if (Headless::Active()) return;
    ApplyCursorState();
}

void InputManager::OnRawInput(HRAWINPUT input)
{
    RAWINPUTHEADER header;
    UINT size = sizeof(header);
    if (GetRawInputData(input, RID_HEADER, &header, &size, sizeof(RAWINPUTHEADER)) != sizeof(header)) return;
    if (header.dwType != RIM_TYPEMOUSE)
    {
        m_pad.OnRawInput(input);
        return;
    }
    RAWINPUT raw;
    size = sizeof(raw);
    if (GetRawInputData(input, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1) return;
    OnRawMouse(raw.data.mouse);
}

void InputManager::OnRawMouse(const RAWMOUSE& mouse)
{
    if (!m_cursorHeld) return;
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) return;
    m_mouseDeltaX += (float)mouse.lLastX;
    m_mouseDeltaY += (float)mouse.lLastY;
}

void InputManager::OnFocusLost()
{
    m_focused = false;
    m_pad.Clear();
    ApplyCursorState();
}

void InputManager::OnFocusGained()
{
    m_focused = true;
    ApplyCursorState();
}

void InputManager::ReleaseCursor()
{
    m_cursorLocked = false;
    ApplyCursorState();
}

void InputManager::BeginScriptTick()
{
    const Headless::Input& in = Headless::BeginTick();
    memcpy(m_keys, in.keys, sizeof(m_keys));
    for (bool& b : m_mouseButtons) b = false;
    m_mouseButtons[MOUSE_LEFT] = in.mouseLeft;
    m_mouseDeltaX = 0.0f;
    m_mouseDeltaY = 0.0f;
    m_pad.SetScripted(in.padDown, in.padPressed, in.leftStick, in.rightStick);
}

void InputManager::EndTick()
{
    memcpy(m_prevKeys, m_keys, sizeof(m_keys));
    memcpy(m_prevMouseButtons, m_mouseButtons, sizeof(m_mouseButtons));
    m_pad.EndTick();

    m_mouseDeltaX = 0.0f;
    m_mouseDeltaY = 0.0f;
}

void InputManager::ApplyCursorState()
{
    if (m_hwnd == nullptr || Headless::Active()) return;

    const bool hold = m_cursorLocked && m_focused;
    if (hold != m_cursorHeld)
    {
        if (!hold) ClipCursor(nullptr);
        m_cursorHeld = hold;
    }
    if (hold)
    {
        RECT clipRect;
        GetClientRect(m_hwnd, &clipRect);
        MapWindowPoints(m_hwnd, nullptr, (POINT*)&clipRect, 2);
        ClipCursor(&clipRect);
    }
}
