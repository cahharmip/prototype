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
	void BeginScriptTick();
	void EndTick();

	bool IsKeyDown(int key) const { return m_keys[key]; }
	bool IsKeyPressed(int key) const { return m_keys[key] && !m_prevKeys[key]; }

	bool IsMouseDown(MOUSEINPUT mouseInput) const { return m_mouseButtons[mouseInput]; }
	bool IsMousePressed(MOUSEINPUT mouseInput) const { return m_mouseButtons[mouseInput] && !m_prevMouseButtons[mouseInput]; }

	float GetMouseDeltaX() const { return m_mouseDeltaX; }
	float GetMouseDeltaY() const { return m_mouseDeltaY; }
	void SetCursorLocked(bool locked) { m_cursorLocked = locked; }
	void ReleaseCursor();

	void OnRawInput(HRAWINPUT input);
	void OnRawMouse(const RAWMOUSE& mouse);
	const Gamepad& GetPad() const { return m_pad; }
	Gamepad& GetPadForTuning() { return m_pad; }
	void OnInputDeviceRemoved(HANDLE device) { m_pad.OnDeviceRemoved(device); }
	void OnFocusLost();
	void OnFocusGained();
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
	bool m_focused = false;
	bool m_cursorHeld = false;
	void ApplyCursorState();
};