#include "InputManager.h"

void InputManager::Update()
{
	// copy current -> prev
	memcpy(m_prevKeys, m_keys, sizeof(m_keys));

	m_mouseDeltaX = 0.0f;
	m_mouseDeltaY = 0.0f;
}

void InputManager::OnMouseMove(int x, int y)
{
	if (m_mouseX == -1)
	{
		m_mouseX = x;
		m_mouseY = y;
		return;
	}

	m_mouseDeltaX = (float)(x - m_mouseX);
	m_mouseDeltaY = (float)(y - m_mouseY);
	m_mouseX = x;
	m_mouseY = y;
}