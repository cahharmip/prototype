#include "Gamepad.h"
#include "../Library/imgui/imgui.h"
#include <hidsdi.h>
#include <hidpi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

#pragma comment(lib, "hid.lib") // HidP_* (the HID report parser that ships with Windows)

namespace
{
	constexpr USHORT kPageGeneric = 0x01; // HID "Generic Desktop" page: sticks, hat
	constexpr USHORT kPageButton = 0x09;  // HID "Button" page: button 1, 2, 3...
	constexpr USAGE kUsageX = 0x30, kUsageY = 0x31, kUsageZ = 0x32, kUsageRx = 0x33, kUsageRy = 0x34, kUsageRz = 0x35, kUsageHat = 0x39;
}

void Gamepad::Register(HWND hwnd)
{
	// Game pad (0x05) + joystick (0x04) on the generic desktop page. DEVNOTIFY = also tell us when a device is removed.
	// No INPUTSINK: reports only arrive while our window has focus (like the keyboard).
	RAWINPUTDEVICE devices[2] = {
		{ kPageGeneric, 0x05, RIDEV_DEVNOTIFY, hwnd },
		{ kPageGeneric, 0x04, RIDEV_DEVNOTIFY, hwnd },
	};
	if (!RegisterRawInputDevices(devices, 2, sizeof(RAWINPUTDEVICE)))
	{
		Debug::Log(L"Gamepad: RegisterRawInputDevices failed, error " + std::to_wstring(GetLastError()) + L"\n");
		return;
	}
	Debug::Log(L"Gamepad: listening for game pads (touch the pad to connect it)\n");
}

void Gamepad::OnRawInput(HRAWINPUT input)
{
	UINT size = 0;
	if (GetRawInputData(input, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) != 0) return;
	if (m_buffer.size() < size) m_buffer.resize(size);
	if (GetRawInputData(input, RID_INPUT, m_buffer.data(), &size, sizeof(RAWINPUTHEADER)) != size) return;

	RAWINPUT* raw = reinterpret_cast<RAWINPUT*>(m_buffer.data());
	if (raw->header.dwType != RIM_TYPEHID || raw->data.hid.dwCount == 0) return;
	++m_reportCount;

	if (m_device == nullptr)
	{
		if (!LoadDevice(raw->header.hDevice)) return;
	}
	else if (raw->header.hDevice != m_device)
	{
		return; // a second pad: ignored (one player)
	}

	// One WM_INPUT can carry several reports back to back: the last one is the newest.
	ULONG length = raw->data.hid.dwSizeHid;
	char* report = reinterpret_cast<char*>(raw->data.hid.bRawData) + (raw->data.hid.dwCount - 1) * length;
	auto layout = reinterpret_cast<PHIDP_PREPARSED_DATA>(m_preparsed.data());

	float lx, ly, rx, ry;
	if (!ReadAxis(kUsageX, report, length, lx) || !ReadAxis(kUsageY, report, length, ly) ||
		!ReadAxis(kUsageZ, report, length, rx) || !ReadAxis(kUsageRz, report, length, ry))
	{
		// A DS4 switched to its "extended" Bluetooth mode sends report 0x11 (vendor data), which has no X/Y.
		if (!m_warnedExtended)
		{
			Debug::Log(L"Gamepad: report without sticks (id " + std::to_wstring((unsigned char)report[0]) +
				L"). Is Steam or DS4Windows running? Close it, then turn the pad off and on.\n");
			m_warnedExtended = true;
		}
		return;
	}
	// 0..1 -> -1..1. HID Y grows DOWNward (verified: stick up = 0), so flip it: up = +.
	m_leftStick = ApplyDeadZone(lx * 2.0f - 1.0f, 1.0f - ly * 2.0f);
	m_rightStick = ApplyDeadZone(rx * 2.0f - 1.0f, 1.0f - ry * 2.0f);
	if (!ReadAxis(kUsageRx, report, length, m_l2)) m_l2 = 0.0f; // DS4: the triggers are Rx / Ry (verified)
	if (!ReadAxis(kUsageRy, report, length, m_r2)) m_r2 = 0.0f;

	uint32_t down = 0;
	USAGE pressed[32];
	ULONG count = 32;
	if (HidP_GetUsages(HidP_Input, kPageButton, 0, pressed, &count, layout, report, length) == HIDP_STATUS_SUCCESS)
	{
		for (ULONG i = 0; i < count; ++i)
		{
			if (pressed[i] >= 1 && pressed[i] <= (USAGE)PadButton::Touchpad) down |= 1u << pressed[i];
		}
	}

	// Hat switch: 0 = up, then clockwise in 45-degree steps (1 = up-right ... 7 = up-left). 8 = released (outside 0..7).
	ULONG hat = 8;
	HidP_GetUsageValue(HidP_Input, kPageGeneric, 0, kUsageHat, &hat, layout, report, length);
	if (hat <= 7)
	{
		if (hat == 7 || hat <= 1) down |= Bit(PadButton::DpadUp);
		if (hat >= 1 && hat <= 3) down |= Bit(PadButton::DpadRight);
		if (hat >= 3 && hat <= 5) down |= Bit(PadButton::DpadDown);
		if (hat >= 5 && hat <= 7) down |= Bit(PadButton::DpadLeft);
	}

	m_pressed |= down & ~m_down; // keep every press until the next tick, even if it is already released
	m_down = down;
}

void Gamepad::OnDeviceRemoved(HANDLE device)
{
	if (device != m_device) return;
	Debug::Log(L"Gamepad: disconnected\n");
	m_device = nullptr;
	m_preparsed.clear();
	Clear();
}

void Gamepad::Clear()
{
	m_down = 0;
	m_pressed = 0;
	m_leftStick = {};
	m_rightStick = {};
	m_l2 = 0.0f;
	m_r2 = 0.0f;
}

void Gamepad::EndTick()
{
	m_pressed = 0;
}

bool Gamepad::LoadDevice(HANDLE device)
{
	UINT size = 0;
	if (GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, nullptr, &size) != 0 || size == 0) return false;
	std::vector<BYTE> preparsed(size);
	if (GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, preparsed.data(), &size) == (UINT)-1) return false;
	auto layout = reinterpret_cast<PHIDP_PREPARSED_DATA>(preparsed.data());

	HIDP_CAPS caps{};
	if (HidP_GetCaps(layout, &caps) != HIDP_STATUS_SUCCESS) return false;
	std::vector<HIDP_VALUE_CAPS> values(caps.NumberInputValueCaps);
	USHORT valueCount = caps.NumberInputValueCaps;
	if (valueCount > 0) HidP_GetValueCaps(HidP_Input, values.data(), &valueCount, layout);

	bool hasX = false, hasY = false;
	for (USHORT i = 0; i < valueCount; ++i)
	{
		const HIDP_VALUE_CAPS& v = values[i];
		USAGE usage = v.IsRange ? v.Range.UsageMin : v.NotRange.Usage;
		if (v.UsagePage != kPageGeneric || usage < kUsageX || usage > kUsageRz) continue;
		m_axisMin[usage - kUsageX] = v.LogicalMin;
		m_axisMax[usage - kUsageX] = v.LogicalMax;
		hasX |= usage == kUsageX;
		hasY |= usage == kUsageY;
	}
	if (!hasX || !hasY)
	{
		if (!m_warnedUnreadable) Debug::Log(L"Gamepad: a HID device sent a report, but it has no X/Y axes: ignored\n");
		m_warnedUnreadable = true;
		return false; // not a pad we can read
	}

	RID_DEVICE_INFO info{};
	info.cbSize = sizeof(info);
	UINT infoSize = sizeof(info);
	GetRawInputDeviceInfoW(device, RIDI_DEVICEINFO, &info, &infoSize);
	wchar_t ids[64];
	swprintf_s(ids, L"VID %04X PID %04X", info.hid.dwVendorId, info.hid.dwProductId);
	Debug::Log(L"Gamepad: connected (" + std::wstring(ids) + L")\n"); // 054C 09CC = your DualShock 4

	m_device = device;
	m_preparsed = std::move(preparsed);
	m_warnedExtended = false;
	return true;
}

bool Gamepad::ReadAxis(USAGE usage, char* report, ULONG length, float& out) const
{
	ULONG value = 0;
	auto layout = reinterpret_cast<PHIDP_PREPARSED_DATA>(const_cast<BYTE*>(m_preparsed.data()));
	if (HidP_GetUsageValue(HidP_Input, kPageGeneric, 0, usage, &value, layout, report, length) != HIDP_STATUS_SUCCESS) return false;

	LONG min = m_axisMin[usage - kUsageX];
	LONG max = m_axisMax[usage - kUsageX];
	if (max <= min) return false;
	out = std::clamp(((LONG)value - min) / (float)(max - min), 0.0f, 1.0f);
	return true;
}

DirectX::XMFLOAT2 Gamepad::ApplyDeadZone(float x, float y) const
{
	// (std::min) in parentheses: windows.h defines a min() macro that would break std::min.
	// Radial dead zone, then rescale so that just outside it = 0 (no jump) and full tilt = 1.
	float length = sqrtf(x * x + y * y);
	if (length < m_deadZone) return { 0.0f, 0.0f };
	float scaled = (std::min)(1.0f, (length - m_deadZone) / (1.0f - m_deadZone));
	return { x / length * scaled, y / length * scaled };
}

void Gamepad::DrawDebugUI() const
{
	ImGui::Text("Pad: %s, reports received: %u", IsConnected() ? "connected" : "NOT connected", m_reportCount);
	ImGui::Text("Left stick %+.2f %+.2f   Right stick %+.2f %+.2f", m_leftStick.x, m_leftStick.y, m_rightStick.x, m_rightStick.y);
	ImGui::Text("L2 %.2f  R2 %.2f  buttons down 0x%05X", m_l2, m_r2, m_down);
}
