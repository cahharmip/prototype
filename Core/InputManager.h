#pragma once
#include "../../pch.h"

class InputManager
{
public:
	static InputManager& Get()
	{
		static InputManager instance;
		return instance;
	}

	void OnKeyDown(WPARAM key) { m_keys[key] = true; }
	void OnKeyUp(WPARAM key) { m_keys[key] = false; }
	void OnMouseMove(int x, int y);

	void Update();

	bool IsKeyDown(int key) const { return m_keys[key]; }
	bool IsKeyPressed(int key) const { return m_keys[key] && !m_prevKeys[key]; }

	float GetMouseDeltaX() const { return m_mouseDeltaX; }
	float GetMouseDeltaY() const { return m_mouseDeltaY; }

private:
	InputManager() = default;

	bool m_keys[256] = {};
	bool m_prevKeys[256] = {};

	int m_mouseX = -1;
	int m_mouseY = -1;
	float m_mouseDeltaX = 0.0f;
	float m_mouseDeltaY = 0.0f;
};