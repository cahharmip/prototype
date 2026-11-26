#include "InputActions.h"
#include "../../../Engine/Core/InputManager.h"
#include <algorithm>

void InputActionSet::SetDefs(std::vector<InputActionDef> defs)
{
	m_defs = std::move(defs);
	m_pressed.assign(m_defs.size(), false);
	m_held.assign(m_defs.size(), false);
	m_heldLast = m_held;
	m_axis.assign(m_defs.size(), InputAxisValue{});
	Consume();
}

int InputActionSet::Find(const std::string& id) const
{
	for (size_t i = 0; i < m_defs.size(); ++i) if (m_defs[i].id == id) return (int)i;
	return -1;
}

void InputActionSet::Read(const InputManager& input)
{
	m_heldLast = m_held;
	const Gamepad& pad = input.GetPad();
	for (size_t i = 0; i < m_defs.size(); ++i)
	{
		const InputActionDef& d = m_defs[i];
		bool pressed = false, held = false;
		for (int k : d.keys) { pressed |= input.IsKeyPressed(k); held |= input.IsKeyDown(k); }
		for (int m : d.mouse) { pressed |= input.IsMousePressed((InputManager::MOUSEINPUT)m); held |= input.IsMouseDown((InputManager::MOUSEINPUT)m); }
		for (int b : d.pad) { pressed |= pad.IsPressed((PadButton)b); held |= pad.IsDown((PadButton)b); }
		if (d.isAxis)
		{
			InputAxisValue v;
			for (int k : d.axis.up) v.y += input.IsKeyDown(k) ? 1.0f : 0.0f;
			for (int k : d.axis.down) v.y -= input.IsKeyDown(k) ? 1.0f : 0.0f;
			for (int k : d.axis.right) v.x += input.IsKeyDown(k) ? 1.0f : 0.0f;
			for (int k : d.axis.left) v.x -= input.IsKeyDown(k) ? 1.0f : 0.0f;
			if (d.axis.leftStick) { const DirectX::XMFLOAT2 s = pad.GetLeftStick(); v.x += s.x; v.y += s.y; }
			m_axis[i] = v;
			held = v.x * v.x + v.y * v.y > 1e-6f; // the legacy Player's "no direction" threshold
		}
		m_pressed[i] = pressed;
		m_held[i] = held;
	}
}

void InputActionSet::ClearThisTick()
{
	m_heldLast = m_held;
	std::fill(m_pressed.begin(), m_pressed.end(), false);
	std::fill(m_held.begin(), m_held.end(), false);
	std::fill(m_axis.begin(), m_axis.end(), InputAxisValue{});
}

void InputActionSet::Inject(const std::vector<bool>& pressed, const std::vector<bool>& held)
{
	m_heldLast = m_held;
	m_pressed = pressed;
	m_held = held;
	m_pressed.resize(m_defs.size(), false);
	m_held.resize(m_defs.size(), false);
}

void InputActionSet::InjectAxis(int action, InputAxisValue value)
{
	if (action < 0 || action >= (int)m_defs.size()) return;
	m_axis[action] = value;
	m_held[action] = value.x * value.x + value.y * value.y > 0.0f;
}

void InputActionSet::TickBuffer(bool ownerFrozen)
{
	for (size_t i = 0; i < m_defs.size(); ++i)
	{
		if (!m_pressed[i] || m_defs[i].bufferFrames <= 0) continue;
		m_slot = (int)i; // file order: the first pressed one wins the tick
		m_framesLeft = m_defs[i].bufferFrames;
		return;
	}
	if (m_framesLeft > 0 && !ownerFrozen)
	{
		--m_framesLeft;
		if (m_framesLeft == 0) m_slot = -1;
	}
}

int InputKeyFromName(const std::string& name)
{
	if (name.size() == 1)
	{
		const char c = name[0];
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
		return -1;
	}
	static const struct { const char* name; int key; } kNamed[] = {
		{ "Space", VK_SPACE }, { "Shift", VK_SHIFT }, { "Control", VK_CONTROL }, { "Tab", VK_TAB }, { "Enter", VK_RETURN } };
	for (const auto& k : kNamed) if (name == k.name) return k.key;
	return -1;
}

int InputMouseFromName(const std::string& name)
{
	if (name == "MouseLeft") return InputManager::MOUSE_LEFT;
	if (name == "MouseRight") return InputManager::MOUSE_RIGHT;
	if (name == "MouseCenter") return InputManager::MOUSE_CENTER;
	return -1;
}

int InputPadFromName(const std::string& name)
{
	static const char* kNames[] = { "", "Square", "Cross", "Circle", "Triangle", "L1", "R1", "L2", "R2", "Share", "Options", "L3", "R3",
		"PS", "Touchpad", "DpadUp", "DpadRight", "DpadDown", "DpadLeft" };
	static_assert(sizeof(kNames) / sizeof(kNames[0]) == (size_t)PadButton::Count, "PadButton names out of date");
	for (int i = 1; i < (int)PadButton::Count; ++i) if (name == kNames[i]) return i;
	return -1;
}
