#pragma once
#include <string>
#include <vector>

class InputManager;

// Input Actions (入力アクション, Unreal Enhanced Input / Unity Input System): an actor reads named actions
// ("attack", "dodge"), never keys. A brain (today: pad + keyboard) presses them; later an AI or a script brain
// presses the same actions through Inject.
//
// Buffer: ONE slot shared by every buffered action, exactly today's Player input buffer:
//   * the newest press replaces an older one (a dodge pressed after an attack cancels the attack's wait)
//   * two presses on the same tick: the action listed FIRST in the actor file wins (today's order is
//     counter, attack, dodge: that order is data, not code)
//   * the slot counts down by one per tick, but not while the owner's timeline is frozen (hit stop): a press
//     during the clash is still there after it; a press tick does not also count down (it is still full when read)
//   * entering a state chosen by a Pressed row uses the slot up; a ClearInputBuffer action clears it (Hurt)
// bufferFrames 0 = not buffered: only "pressed this tick" is seen, and it never touches the slot.
// An AXIS action (e.g. "move") is a 2D value instead of a button: (right, up) from four key lists + the left stick,
// summed as the legacy Player summed them (keys, then the stick). "held" = the value is not zero; it is never
// buffered. Which way it points in the world (camera relative ...) is the reader's business, not the input's.
struct InputAxisDef
{
	std::vector<int> up, down, left, right; // virtual keys
	bool leftStick = false;
};

struct InputActionDef
{
	std::string id;
	std::string name;
	std::vector<int> keys;  // virtual keys ('J', VK_SPACE ...)
	std::vector<int> mouse; // InputManager::MOUSEINPUT
	std::vector<int> pad;   // PadButton
	int bufferFrames = 0;   // frames@60, counted on the owner's timeline clock (frozen = paused)
	bool isAxis = false;
	InputAxisDef axis;
};

struct InputAxisValue { float x = 0.0f; float y = 0.0f; }; // x right +, y up (forward) +

class InputActionSet
{
public:
	void SetDefs(std::vector<InputActionDef> defs);
	int Find(const std::string& id) const; // -1 = no such action

	void Read(const InputManager& input); // this tick's presses / holds from the pad and keyboard
	void ClearThisTick();                 // no brain this tick: nothing pressed or held
	void Inject(const std::vector<bool>& pressed, const std::vector<bool>& held); // another brain presses them
	void InjectAxis(int action, InputAxisValue value); // another brain moves an axis (a script's run-in)
	void TickBuffer(bool ownerFrozen);    // after Read / Inject

	InputAxisValue Axis(int action) const { return m_axis[action]; }

	bool PressedNow(int action) const { return m_pressed[action]; }
	bool Held(int action) const { return m_held[action]; }
	bool Released(int action) const { return !m_held[action] && m_heldLast[action]; }
	bool Buffered(int action) const { return m_slot == action && m_framesLeft > 0; } // the row "is pressed"
	void Consume() { m_slot = -1; m_framesLeft = 0; }

	int SlotAction() const { return m_slot; }
	int SlotFramesLeft() const { return m_framesLeft; }
	const std::vector<InputActionDef>& Defs() const { return m_defs; }

private:
	std::vector<InputActionDef> m_defs;
	std::vector<bool> m_pressed, m_held, m_heldLast;
	std::vector<InputAxisValue> m_axis;
	int m_slot = -1;
	int m_framesLeft = 0;
};

// names used in actor files: "J", "Space", "MouseLeft", "R1", "Cross" ...; -1 = unknown
int InputKeyFromName(const std::string& name);
int InputMouseFromName(const std::string& name);
int InputPadFromName(const std::string& name);
