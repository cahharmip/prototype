#pragma once
#include "CameraTuning.h"
#include "../../Engine/Core/Perlin1D.h"
#include <DirectXMath.h>
#include <vector>

class CameraImpulses
{
public:
	struct Offsets
	{
		DirectX::XMFLOAT3 view{};
		DirectX::XMFLOAT3 eye{};
		DirectX::XMFLOAT3 look{};
	};

	void Kick(const CameraTuning::Kick& shape);
	void Update(float realDeltaTime, bool driftOn, const CameraTuning::Drift& drift);
	Offsets Evaluate(float yawDeg, float pitchDeg, float distance, const CameraTuning::Drift& drift) const;
	void Clear() { m_kicks.clear(); m_driftWeight = 0.0f; }
	int GetActiveKicks() const { return (int)m_kicks.size(); }

private:
	struct Active
	{
		CameraTuning::Kick shape;
		float time = 0.0f;
	};
	static float Response(const CameraTuning::Kick& shape, float time);
	static float SettleSeconds(const CameraTuning::Kick& shape);

	std::vector<Active> m_kicks;
	float m_time = 0.0f;
	float m_driftWeight = 0.0f;
	Perlin1D m_noise{ 4242 };
};
