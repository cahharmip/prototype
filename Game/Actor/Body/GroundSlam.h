#pragma once
#include "../../../Engine/Component/Component.h"
#include <DirectXMath.h>
#include <string>

class SignalBoard;
class GameObject;
class ParticleSystem;

class GroundSlam : public Component
{
public:
	struct Burst
	{
		int count = 0;
		float spread = 0.0f;
		float speedMin = 0.0f;
		float speedMax = 0.0f;
		float lifeMin = 0.25f;
		float lifeMax = 0.5f;
		float length = 0.0f;
	};
	struct Tuning
	{
		std::string box = "slam";
		std::string signal = "SlamLanded";
		DirectX::XMFLOAT4 color{ 1.0f, 0.55f, 0.2f, 1.0f };
		float feetLift = 0.05f;
		int ringPoints = 16;
		Burst middle{ 24, 1.5f, 2.0f, 6.0f, 0.25f, 0.5f, 0.3f };
		float middleRise = 0.3f;
		Burst edge{ 4, 0.25f, 3.0f, 6.0f, 0.25f, 0.45f, 0.3f };
		float edgeOutward = 0.3f;
	};

	void Read(const std::string& actorFile);
	bool IsOn() const { return m_on; }
	Tuning& GetTuning() { return m_tuning; }

	void Land(DirectX::XMFLOAT3 center, float feetY, float radius, SignalBoard* directorInbox, GameObject* source) const;
	void EmitRing(ParticleSystem& particles, DirectX::XMFLOAT3 ground, float radius) const;

private:
	Tuning m_tuning;
	bool m_on = false;
};
