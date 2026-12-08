#pragma once
#include "CameraTuning.h"
#include <DirectXMath.h>
#include <vector>

class GameObject;

class FramingLayer
{
public:
	struct Offsets
	{
		float back = 0.0f, up = 0.0f, lookUp = 0.0f;
		float limbShare = 0.0f;
	};

	void Play(const CameraTuning::FramingProfile& profile, const GameObject* subject);
	void Release(const std::string& id);
	void Update(float realDeltaTime);
	Offsets Evaluate() const;
	bool LimbPoint(DirectX::XMFLOAT3& out);
	int GetRunning() const { return (int)m_running.size(); }

private:
	struct Run
	{
		CameraTuning::FramingProfile profile;
		float time = 0.0f;
		float releasedAt = -1.0f;
		float releasedWeight = 0.0f;
	};
	static float Weight(const Run& run);
	static bool Over(const Run& run);

	std::vector<Run> m_running;
	const GameObject* m_subject = nullptr;
	DirectX::XMFLOAT3 m_limb{};
	bool m_hasLimb = false;
};
