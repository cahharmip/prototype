#pragma once
#include <string>
#include <vector>

class InputManager;

struct InputAxisDef
{
	std::vector<int> up, down, left, right;
	bool leftStick = false;
};

struct InputActionDef
{
	std::string id;
	std::string name;
	std::vector<int> keys;
	std::vector<int> mouse;
	std::vector<int> pad;
	int bufferFrames = 0;
	bool isAxis = false;
	InputAxisDef axis;
};

struct InputAxisValue { float x = 0.0f; float y = 0.0f; };

class InputActionSet
{
public:
	void SetDefs(std::vector<InputActionDef> defs);
	int Find(const std::string& id) const;

	void Read(const InputManager& input);
	void ClearThisTick();
	void Inject(const std::vector<bool>& pressed, const std::vector<bool>& held);
	void InjectAxis(int action, InputAxisValue value);
	void TickBuffer(bool ownerFrozen);

	InputAxisValue Axis(int action) const { return m_axis[action]; }

	bool PressedNow(int action) const { return m_pressed[action]; }
	bool Held(int action) const { return m_held[action]; }
	bool Released(int action) const { return !m_held[action] && m_heldLast[action]; }
	bool Buffered(int action) const { return m_slot == action && m_framesLeft > 0; }
	void Consume() { m_slot = -1; m_framesLeft = 0; }

	int GetSlotAction() const { return m_slot; }
	int GetSlotFramesLeft() const { return m_framesLeft; }
	const std::vector<InputActionDef>& GetDefs() const { return m_defs; }

private:
	std::vector<InputActionDef> m_defs;
	std::vector<bool> m_pressed, m_held, m_heldLast;
	std::vector<InputAxisValue> m_axis;
	int m_slot = -1;
	int m_framesLeft = 0;
};

int InputKeyFromName(const std::string& name);
int InputMouseFromName(const std::string& name);
int InputPadFromName(const std::string& name);
