#pragma once
#include "CameraTuning.h"
#include <DirectXMath.h>

// S9b (D-82): the lock-on shot, in two steps the Director approved (diagram 11/28):
//   B Frame():   the fighters' gap + the enemy's size -> how far back / up / to the side the camera sits, and
//                which height on the enemy the pitch aims at. Close: back and up so the enemy fits; far: in, lower.
//   A Compose(): the camera's own yaw (an orbit around the player), turned only when the enemy's place on the
//                screen leaves the dead zone: gently in the soft zone, fast outside it, never past the hard limit.
// The rig owns only the composer's yaw. It never writes the player's move basis: that stays on the player -> enemy
// axis in MainCamera, so the look can drift while W keeps walking straight at the enemy.
class LockOnRig
{
public:
	struct Shot
	{
		float back = 0.0f, up = 0.0f, side = 0.0f; // m, in the camera's own yaw around the player's feet
		float lookHeight = 0.0f;                   // m above the enemy's feet
	};
	enum class Zone { Dead, Soft, Fast, Hard };
	struct Readout
	{
		float yaw = 0.0f;      // degrees, the composed yaw (before the impulse layer)
		float screenX = 0.0f;  // the enemy's x on screen after this frame's turn (-1 .. 1)
		Zone zone = Zone::Dead;
		Shot shot;
		float axisDriftDeg = 0.0f; // the composed yaw minus the player -> enemy axis (-180 .. 180), after the cap
		bool driftCapped = false;  // the cap turned the yaw back this frame
	};

	static Shot Frame(const CameraTuning::Framing& framing, float gap, float enemyHeight, float fovYDeg);
	// where the eye sits for a yaw (the orbit around the player)
	static DirectX::XMFLOAT3 EyeFor(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot);

	// lock-on starts: the yaw that puts `target` at the composer's centre, so the first frame is already at rest
	// (within the axis cap: axisYawDeg = the player -> enemy axis, the move basis)
	void Start(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg);
	// one frame (real seconds): returns the yaw to show
	float Compose(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg, float realDeltaTime);
	const Readout& Last() const { return m_readout; }

private:
	// screen x of `target` for a yaw (only the turn around Y: the pitch is the framing's, and small)
	static float ScreenX(const DirectX::XMFLOAT3& anchor, float yawDeg, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX);
	// the yaw that puts `target` at screen x `x`. The eye moves with the yaw, so it is solved by a few fixed-point steps
	static float YawFor(float x, float startYaw, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target, float tanHalfFovX);
	// the last step of a frame: m_yaw back inside the axis cap, and the readout of what is shown
	void CapAndRead(const CameraTuning::Composer& c, const DirectX::XMFLOAT3& anchor, const Shot& shot, const DirectX::XMFLOAT3& target,
		float tanHalfFovX, float axisYawDeg, Zone zone);

	float m_yaw = 0.0f;
	Readout m_readout;
};
