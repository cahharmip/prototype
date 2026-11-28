#pragma once
#include "CameraTuning.h"
#include "../../Engine/Core/Perlin1D.h"
#include <DirectXMath.h>
#include <vector>

// S9b E impulse layer (D-82): additive offsets on top of the finished framing, never a change of the shot itself
// (blends, the composer and the arm collision all work on the steady framing, like the existing shake).
//   kicks: named shapes from camera.json, started by the Director's camera.Kick(name); any number can overlap
//   drift: the slight always-on handheld turn, faded in while lock-on runs
// Real time throughout (MainCamera::Update is given real seconds).
class CameraImpulses
{
public:
	struct Offsets
	{
		DirectX::XMFLOAT3 view{}; // moves the eye and the look point together
		DirectX::XMFLOAT3 eye{};  // moves only the eye (a punch in / out)
		DirectX::XMFLOAT3 look{}; // moves only the look point (a turn)
	};

	void Kick(const CameraTuning::Kick& shape);
	void Update(float realDeltaTime, bool driftOn, const CameraTuning::Drift& drift);
	// in the axes of the view being shown; distance = eye -> look point (a turn of N degrees moves the look by that)
	Offsets Evaluate(float yawDeg, float pitchDeg, float distance, const CameraTuning::Drift& drift) const;
	void Clear() { m_kicks.clear(); m_driftWeight = 0.0f; }
	int ActiveKicks() const { return (int)m_kicks.size(); }

private:
	struct Active
	{
		CameraTuning::Kick shape;
		float time = 0.0f; // real seconds since the kick
	};
	// 1 at the first swing's peak: the damped spring's swing from rest after one push, divided by that peak
	static float Response(const CameraTuning::Kick& shape, float time);
	static float SettleSeconds(const CameraTuning::Kick& shape);

	std::vector<Active> m_kicks;
	float m_time = 0.0f;        // real seconds, the drift noise's input
	float m_driftWeight = 0.0f; // 0 .. 1 (faded by drift.fadeSeconds)
	Perlin1D m_noise{ 4242 };   // its own seed: the drift never looks like the shake (777) or the counter's noise
};
