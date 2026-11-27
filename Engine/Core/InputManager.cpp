#include "InputManager.h"

void InputManager::Init(HWND hwnd)
{
    m_hwnd = hwnd;
    m_pad.Register(hwnd);
    if (Headless::Active()) return; // headless: never move the OS cursor
    RECT rect;
    GetClientRect(m_hwnd, &rect);
    POINT center = { (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
    ClientToScreen(m_hwnd, &center);

    POINT curPos;
    GetCursorPos(&curPos);
    SetCursorPos(center.x, center.y);
}

void InputManager::Update()
{
    if (Headless::Active()) return; // headless: no OS cursor read / move; mouse delta stays 0
    if (m_cursorLocked)
    {
        RECT rect;
        GetClientRect(m_hwnd, &rect);
        POINT center = { (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
        ClientToScreen(m_hwnd, &center);

        POINT curPos;
        GetCursorPos(&curPos);

        m_mouseDeltaX += (float)(curPos.x - center.x);
        m_mouseDeltaY += (float)(curPos.y - center.y);

        SetCursorPos(center.x, center.y);
    }
}

// headless: overwrite everything the OS could have written since the last tick (keys, mouse button,
// pad), so the game reads only the script, through the same getters as live input.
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
    if (m_hwnd == nullptr) return;

    if (m_cursorLocked != m_cursorHidden)
    {
        ShowCursor(m_cursorHidden ? false : true);
        m_cursorHidden = m_cursorLocked;
    }

    if (m_cursorLocked)
    {
        RECT clipRect;
        GetClientRect(m_hwnd, &clipRect);
        MapWindowPoints(m_hwnd, nullptr, (POINT*)&clipRect, 2);
        ClipCursor(&clipRect);
    }
    else
    {
        ClipCursor(nullptr);
    }
}
