#pragma once
#include "CameraTuning.h"
#include <DirectXMath.h>

class LockOnRig
{
public:
	struct Shot
	{
		float back = 0.0f, up = 0.0f, side = 0.0f;
		float lookHeight = 0.0f;
	};
	enum class Zone { Dead, Soft, Fast, Hard };
	struct Readout
	{
		float yaw = 0.0f;
		float screenX = 0.0f;
		Zone zone = Zone::Dead;
		Shot shot;
		float axisDriftDeg = 0.0f;
		bool driftCapped = false;
	};

	static Shot Frame(const CameraTuning::Framing& framing, float gap, float enemyHeight, float fovYDeg);
	static DirectX::XMFLOAT3 EyeFor(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot);

	void Start(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg);
	float Compose(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg, float realDeltaTime);
	const Readout& GetLast() const { return m_readout; }

private:
	static float ScreenX(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX);
	static float YawFor(float x, float startYaw, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX);
	void CapAndRead(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg, Zone zone);

	float m_yaw = 0.0f;
	Readout m_readout;
};
