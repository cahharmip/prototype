#pragma once
#include "../pch.h"
#include <hidusage.h> // USAGE

// PlayStation button names. The numbers are the HID button usages of a DualShock 4,
// verified on your pad (staging/gamepad_research_log.md, section 5). D-pad entries come from the hat switch.
enum class PadButton
{
	Square = 1, Cross, Circle, Triangle,
	L1, R1, L2, R2,
	Share, Options, L3, R3,
	PS, Touchpad,
	DpadUp, DpadRight, DpadDown, DpadLeft,
	Count
};

// One game pad read through Raw Input (WM_INPUT) and Windows' HID parser (HidP_*).
// Works for a DualShock 4 over Bluetooth or USB (and any HID game pad with the same usages).
// It does NOT read Xbox pads: those use XInput, not HID game-pad reports.
//
// Data flow: Window::WndProc -> InputManager -> OnRawInput (up to ~580 reports/s, latest wins)
//            game tick reads the state -> InputManager::EndTick -> EndTick here ("pressed" edges used up)
class Gamepad
{
public:
	void Register(HWND hwnd);            // ask Windows to send this window the game-pad reports
	void OnRawInput(HRAWINPUT input);    // WM_INPUT
	void OnDeviceRemoved(HANDLE device); // WM_INPUT_DEVICE_CHANGE, GIDC_REMOVAL
	void Clear();                        // window lost focus: Windows stops sending reports, so drop the last state
	void EndTick();
	// headless: the script's state for this tick (no dead zone: the script's values are exact)
	void SetScripted(uint32_t down, uint32_t pressed, DirectX::XMFLOAT2 left, DirectX::XMFLOAT2 right)
	{
		m_down = down; m_pressed = pressed; m_leftStick = left; m_rightStick = right; m_l2 = 0.0f; m_r2 = 0.0f;
	}

	bool IsConnected() const { return m_device != nullptr; }
	bool IsDown(PadButton b) const { return (m_down & Bit(b)) != 0; }
	bool IsPressed(PadButton b) const { return (m_pressed & Bit(b)) != 0; } // went down since the last tick (never missed, even if released again)

	DirectX::XMFLOAT2 GetLeftStick() const { return m_leftStick; }   // -1..1, x right +, y up +, dead zone applied
	DirectX::XMFLOAT2 GetRightStick() const { return m_rightStick; }
	float GetL2() const { return m_l2; } // 0..1
	float GetR2() const { return m_r2; }

	float m_deadZone = 0.15f; // TUNE: at rest your sticks sit up to ~5% off center

	void DrawDebugUI() const; // F1: live state, to check that reports arrive

private:
	static uint32_t Bit(PadButton b) { return 1u << (uint32_t)b; }
	bool LoadDevice(HANDLE device);                                   // cache the report layout (preparsed data) of a new device
	bool ReadAxis(USAGE usage, char* report, ULONG length, float& out) const; // 0..1 using the device's logical range
	DirectX::XMFLOAT2 ApplyDeadZone(float x, float y) const;

	HANDLE m_device = nullptr;          // the pad we listen to (the first one that sends a readable report)
	std::vector<BYTE> m_preparsed;      // HidP layout for m_device
	std::vector<BYTE> m_buffer;         // WM_INPUT data, reused (no allocation per report)
	LONG m_axisMin[6] = {};             // logical range per axis usage 0x30..0x35 (X, Y, Z, Rx, Ry, Rz)
	LONG m_axisMax[6] = {};
	bool m_warnedExtended = false;
	bool m_warnedUnreadable = false;
	uint32_t m_reportCount = 0;         // every HID report received (F1 debug UI)

	uint32_t m_down = 0;                // bit per PadButton
	uint32_t m_pressed = 0;             // collected between ticks, cleared in EndTick
	DirectX::XMFLOAT2 m_leftStick{};
	DirectX::XMFLOAT2 m_rightStick{};
	float m_l2 = 0.0f;
	float m_r2 = 0.0f;
};
