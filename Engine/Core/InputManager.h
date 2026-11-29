#pragma once
#include "../pch.h"
#include "Gamepad.h"
#include "Headless.h"

class InputManager
{
public:
	static InputManager& Get()
	{
		static InputManager instance;
		return instance;
	}

	enum MOUSEINPUT
	{
		MOUSE_LEFT = 0,
		MOUSE_RIGHT = 1,
		MOUSE_CENTER = 2
	};

	void Init(HWND hwnd);
	void OnKeyDown(WPARAM key) { m_keys[key] = true; }
	void OnKeyUp(WPARAM key) { m_keys[key] = false; }

	void OnMouseDown(MOUSEINPUT mouseInput) { m_mouseButtons[mouseInput] = true; }
	void OnMouseUp(MOUSEINPUT mouseInput) { m_mouseButtons[mouseInput] = false; }

	void Update();
	void BeginScriptTick(); // headless: before each game update, this tick's input from the script
	void EndTick(); // after each game update: "pressed" edges and mouse movement are used up

	bool IsKeyDown(int key) const { return m_keys[key]; }
	bool IsKeyPressed(int key) const { return m_keys[key] && !m_prevKeys[key]; }

	bool IsMouseDown(MOUSEINPUT mouseInput) const { return m_mouseButtons[mouseInput]; }
	bool IsMousePressed(MOUSEINPUT mouseInput) const { return m_mouseButtons[mouseInput] && !m_prevMouseButtons[mouseInput]; }

	// Mouse movement since the last tick, in raw mouse counts (Raw Input), only while the cursor is held.
	// The OS cursor is never moved: the counts come from the mouse itself, not from where the cursor went.
	float GetMouseDeltaX() const { return m_mouseDeltaX; }
	float GetMouseDeltaY() const { return m_mouseDeltaY; }
	// Locked = the camera wants the mouse. The cursor is held (hidden + kept inside the window) only while the
	// window is also the active app, so Alt+Tab or a click in another window gets the cursor back.
	void SetCursorLocked(bool locked) { m_cursorLocked = locked; }
	void ReleaseCursor(); // the window is closing: give the cursor back now, not on the next frame

	// Raw Input (WM_INPUT), fed by Window::WndProc: mouse reports turn the camera, game pad reports go to the pad
	void OnRawInput(HRAWINPUT input);
	void OnRawMouse(const RAWMOUSE& mouse);
	// Game pad (PS4 DualShock 4 over Bluetooth/USB)
	const Gamepad& GetPad() const { return m_pad; }
	Gamepad& GetPadForTuning() { return m_pad; } // F1 dead-zone slider
	void OnInputDeviceRemoved(HANDLE device) { m_pad.OnDeviceRemoved(device); }
	void OnFocusLost();   // WM_ACTIVATEAPP false
	void OnFocusGained(); // WM_ACTIVATEAPP true
private:
	InputManager() = default;

	bool m_keys[256] = {};
	bool m_prevKeys[256] = {};

	bool m_mouseButtons[8] = {};
	bool m_prevMouseButtons[8] = {};

	float m_mouseDeltaX = 0.0f;
	float m_mouseDeltaY = 0.0f;
	HWND m_hwnd = nullptr;
	Gamepad m_pad;
	bool m_cursorLocked = false;
	bool m_focused = false;    // set only by WM_ACTIVATEAPP (it arrives while the window is first shown, before Init)
	bool m_cursorHeld = false; // what ApplyCursorState last did to the OS cursor: hidden + clipped
	void ApplyCursorState();
};