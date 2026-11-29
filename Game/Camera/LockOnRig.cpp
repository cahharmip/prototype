#include "LockOnRig.h"
#include <algorithm>
#include <cmath>

namespace
{
	// 8 steps: each one shrinks the error by about (eye arm / enemy distance), < 0.7 even with the enemy close
	constexpr int kYawSolveSteps = 8;
	// past this the enemy is beside / behind the eye and tan() has no screen x: treat it as far outside
	constexpr float kBesideDeg = 89.0f;

	float ShortestAngle(float fromDeg, float toDeg) // -180 .. 180, the short way round
	{
		return DirectX::XMConvertToDegrees(DirectX::XMScalarModAngle(DirectX::XMConvertToRadians(toDeg - fromDeg)));
	}
	float BearingDeg(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to)
	{
		return DirectX::XMConvertToDegrees(atan2f(to.x - from.x, to.z - from.z)); // 0 = +Z, as MainCamera's orbits
	}
}

LockOnRig::Shot LockOnRig::Frame(const CameraTuning::Framing& framing, float gap, float enemyHeight, float fovYDeg)
{
	const std::vector<CameraTuning::FramingKey>& keys = framing.keys;
	CameraTuning::FramingKey k = keys.front();
	if (gap >= keys.back().gap) k = keys.back();
	else
		for (size_t i = 1; i < keys.size(); ++i)
			if (gap < keys[i].gap)
			{
				const CameraTuning::FramingKey& a = keys[i - 1];
				const CameraTuning::FramingKey& b = keys[i];
				const float t = std::clamp((gap - a.gap) / (b.gap - a.gap), 0.0f, 1.0f); // below the first key: it holds
				k.back = a.back + (b.back - a.back) * t;
				k.up = a.up + (b.up - a.up) * t;
				k.side = a.side + (b.side - a.side) * t;
				k.lookShare = a.lookShare + (b.lookShare - a.lookShare) * t;
				break;
			}
	Shot s{ k.back, k.up, k.side, k.lookShare * enemyHeight };
	// the enemy's size: its whole height must fit in enemyFitShare of the screen. The eye is about (gap + back) from it,
	// so a big enemy close up pushes the camera further back than the curve alone would
	const float fitDistance = enemyHeight / (framing.enemyFitShare * 2.0f * tanf(DirectX::XMConvertToRadians(fovYDeg) * 0.5f));
	s.back = (std::max)(s.back, fitDistance - gap);
	return s;
}

DirectX::XMFLOAT3 LockOnRig::EyeFor(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot)
{
	// right-handed, Y-up (as Player::ReadInput): forward = (sin, 0, cos), right = (-cos, 0, sin)
	const float y = DirectX::XMConvertToRadians(yawDeg);
	const float fx = sinf(y), fz = cosf(y), rx = -cosf(y), rz = sinf(y);
	return { anchor.x + rx * shot.side - fx * shot.back, anchor.y + shot.up, anchor.z + rz * shot.side - fz * shot.back };
}

float LockOnRig::ScreenX(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX)
{
	// target direction b, view yaw y: on screen x = sin(y - b) / cos(y - b), over the half-width's tangent
	const float off = ShortestAngle(BearingDeg(EyeFor(anchor, yawDeg, shot), target), yawDeg);
	if (fabsf(off) >= kBesideDeg) return off > 0.0f ? 1e3f : -1e3f;
	return tanf(DirectX::XMConvertToRadians(off)) / tanHalfFovX;
}

float LockOnRig::YawFor(float x, float startYaw, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX)
{
	const float offDeg = DirectX::XMConvertToDegrees(atanf(x * tanHalfFovX)); // y - b for that screen x
	float yaw = startYaw;
	for (int i = 0; i < kYawSolveSteps; ++i)
	{
		const float next = BearingDeg(EyeFor(anchor, yaw, shot), target) + offDeg;
		yaw += ShortestAngle(yaw, next); // stay continuous with the start (no 360 jumps)
	}
	return yaw;
}

void LockOnRig::Start(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
	float tanHalfFovX, float axisYawDeg)
{
	// the solve starts from "behind the player, facing the target"
	m_yaw = YawFor(c.centerX, BearingDeg(anchor, target), anchor, shot, target, tanHalfFovX);
	CapAndRead(c, anchor, shot, target, tanHalfFovX, axisYawDeg, Zone::Dead);
}

void LockOnRig::CapAndRead(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
	float tanHalfFovX, float axisYawDeg, Zone zone)
{
	// last, after the hard limit: turning back toward the axis brings the enemy nearer the middle of the screen (on
	// the axis the player stands between the eye and the enemy), so the cap does not undo the hard limit
	float drift = ShortestAngle(axisYawDeg, m_yaw);
	const bool capped = fabsf(drift) > c.maxAxisDriftDeg;
	if (capped)
	{
		drift = drift > 0.0f ? c.maxAxisDriftDeg : -c.maxAxisDriftDeg;
		m_yaw += ShortestAngle(m_yaw, axisYawDeg + drift); // continuous with the last frame (no 360 jump)
	}
	m_readout = Readout{ m_yaw, ScreenX(anchor, m_yaw, shot, target, tanHalfFovX), zone, shot, drift, capped };
}

float LockOnRig::Compose(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
	float tanHalfFovX, float axisYawDeg, float realDeltaTime)
{
	const float off = ScreenX(anchor, m_yaw, shot, target, tanHalfFovX) - c.centerX;
	const float side = off > 0.0f ? 1.0f : -1.0f;
	const float out = fabsf(off);
	Zone zone = Zone::Dead;
	if (out > c.deadZone)
	{
		// the turn heads for the zone's inner edge, never past it: the enemy comes back to rest at the dead zone's
		// edge (no overshoot, no wobble around the centre)
		float edge, degPerSec;
		if (out <= c.softZone)
		{
			zone = Zone::Soft;
			edge = c.deadZone;
			degPerSec = c.softTurnDegPerSec * (out - c.deadZone) / (c.softZone - c.deadZone); // faster the further out
		}
		else
		{
			zone = Zone::Fast;
			edge = c.softZone;
			degPerSec = c.fastTurnDegPerSec;
		}
		const float edgeYaw = YawFor(c.centerX + side * edge, m_yaw, anchor, shot, target, tanHalfFovX);
		const float step = degPerSec * realDeltaTime;
		m_yaw += std::clamp(ShortestAngle(m_yaw, edgeYaw), -step, step);
	}
	// the hard limit: whatever the turn speeds, the enemy is never further out than this after the frame
	const float after = ScreenX(anchor, m_yaw, shot, target, tanHalfFovX) - c.centerX;
	if (fabsf(after) > c.hardLimit)
	{
		zone = Zone::Hard;
		m_yaw = YawFor(c.centerX + (after > 0.0f ? c.hardLimit : -c.hardLimit), m_yaw, anchor, shot, target, tanHalfFovX);
	}
	CapAndRead(c, anchor, shot, target, tanHalfFovX, axisYawDeg, zone);
	return m_yaw;
}
