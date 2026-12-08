#pragma once
#include "../../../Engine/Component/Component.h"
#include <DirectXMath.h>
#include <string>

class Skeleton;

class NeckTwist : public Component
{
public:
	struct Tuning
	{
		std::string bone = "mixamorig:Neck";
		DirectX::XMFLOAT3 axis{ 0.0f, 1.0f, 0.0f };
		float share = 1.0f;
		float returnDegreesPerSecond = 300.0f;
	};

	void Read(const std::string& actorFile);
	bool IsOn() const { return m_on; }
	Tuning& GetTuning() { return m_tuning; }

	void Keep() { m_trackedThisFrame = true; }
	void Twist(float degrees) { m_degrees = degrees * m_tuning.share; }
	void Update(Skeleton& skeleton, float deltaTime);

private:
	Tuning m_tuning;
	bool m_on = false;
	float m_degrees = 0.0f;
	bool m_trackedThisFrame = false;
	bool m_applied = false;
};
