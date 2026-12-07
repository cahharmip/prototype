#pragma once
#include "../pch.h"
#include <hidusage.h>

enum class PadButton
{
	Square = 1, Cross, Circle, Triangle,
	L1, R1, L2, R2,
	Share, Options, L3, R3,
	PS, Touchpad,
	DpadUp, DpadRight, DpadDown, DpadLeft,
	Count
};

class Gamepad
{
public:
	void Register(HWND hwnd);
	void OnRawInput(HRAWINPUT input);
	void OnDeviceRemoved(HANDLE device);
	void Clear();
	void EndTick();
	void SetScripted(uint32_t down, uint32_t pressed, DirectX::XMFLOAT2 left, DirectX::XMFLOAT2 right)
	{
		m_down = down; m_pressed = pressed; m_leftStick = left; m_rightStick = right; m_l2 = 0.0f; m_r2 = 0.0f;
	}

	bool IsConnected() const { return m_device != nullptr; }
	bool IsDown(PadButton b) const { return (m_down & Bit(b)) != 0; }
	bool IsPressed(PadButton b) const { return (m_pressed & Bit(b)) != 0; }

	DirectX::XMFLOAT2 GetLeftStick() const { return m_leftStick; }
	DirectX::XMFLOAT2 GetRightStick() const { return m_rightStick; }
	float GetL2() const { return m_l2; }
	float GetR2() const { return m_r2; }

	float m_deadZone = 0.15f;

	void DrawDebugUI() const;

private:
	static uint32_t Bit(PadButton b) { return 1u << (uint32_t)b; }
	bool LoadDevice(HANDLE device);
	bool ReadAxis(USAGE usage, char* report, ULONG length, float& out) const;
	DirectX::XMFLOAT2 ApplyDeadZone(float x, float y) const;

	HANDLE m_device = nullptr;
	std::vector<BYTE> m_preparsed;
	std::vector<BYTE> m_buffer;
	LONG m_axisMin[6] = {};
	LONG m_axisMax[6] = {};
	bool m_warnedExtended = false;
	bool m_warnedUnreadable = false;
	uint32_t m_reportCount = 0;

	uint32_t m_down = 0;
	uint32_t m_pressed = 0;
	DirectX::XMFLOAT2 m_leftStick{};
	DirectX::XMFLOAT2 m_rightStick{};
	float m_l2 = 0.0f;
	float m_r2 = 0.0f;
};
