#include "InputManager.h"

void InputManager::Init(HWND hwnd)
{
    m_hwnd = hwnd;
    m_pad.Register(hwnd);
    if (Headless::Active()) return; // headless: the script is the only mouse; the OS cursor is never touched

    // Generic desktop page (0x01), mouse (0x02). No RIDEV_NOLEGACY: ImGui and the buttons still need WM_MOUSEMOVE /
    // WM_LBUTTONDOWN. No RIDEV_INPUTSINK: reports only arrive while this window has focus.
    const RAWINPUTDEVICE mouse = { 0x01, 0x02, 0, hwnd };
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(RAWINPUTDEVICE)))
        Debug::Log(L"Input: RegisterRawInputDevices (mouse) failed, error " + std::to_wstring(GetLastError()) + L"\n");
}

void InputManager::Update()
{
    if (Headless::Active()) return; // headless: never hides or clips the OS cursor; mouse delta stays 0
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
    // A free cursor is pointing at something (another window, the F1 panel), not turning the camera.
    if (!m_cursorHeld) return;
    // Absolute reports (remote desktop, pen tablets) are positions, not movement: they cannot be added up as counts.
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) return;
    // Several reports can arrive between two ticks (a 1000 Hz mouse): they add up until a tick uses them.
    m_mouseDeltaX += (float)mouse.lLastX;
    m_mouseDeltaY += (float)mouse.lLastY;
}

void InputManager::OnFocusLost()
{
    m_focused = false;
    m_pad.Clear(); // no more reports until focus comes back: don't keep walking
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
    if (m_hwnd == nullptr || Headless::Active()) return;

    const bool hold = m_cursorLocked && m_focused;
    if (hold != m_cursorHeld)
    {
        ShowCursor(hold ? FALSE : TRUE); // a display counter: called once per change, so it stays balanced
        // Released once, on the change only: clearing the clip every frame would undo the clip of the app he is in.
        if (!hold) ClipCursor(nullptr);
        m_cursorHeld = hold;
    }
    if (hold)
    {
        // Every frame while held: the window may have been moved or resized since the last one.
        RECT clipRect;
        GetClientRect(m_hwnd, &clipRect);
        MapWindowPoints(m_hwnd, nullptr, (POINT*)&clipRect, 2);
        ClipCursor(&clipRect);
    }
}
