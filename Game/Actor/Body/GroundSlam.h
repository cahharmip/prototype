#pragma once
#include <DirectXMath.h>
#include <string>

class EventBoard;
class GameObject;
class ParticleSystem;

// A blow that meets the ground, from the actor file's "groundSlam": where its box opens (or where a cutscene lands the
// body), the Director hears its event at that spot on the ground (its cue plays the textured dust and the ring on the
// sand) and spark dust rolls out: one burst in the middle and a ring of bursts at the box's radius, so the ring shows
// how far the slam reaches.
class GroundSlam
{
public:
	struct Burst
	{
		int count = 0;
		float spread = 0.0f;    // 0 = a thin jet, 1+ = almost every direction
		float speedMin = 0.0f;  // m/s
		float speedMax = 0.0f;
		float lifeMin = 0.25f;  // seconds of game time
		float lifeMax = 0.5f;
		float length = 0.0f;    // streak length at full speed
	};
	struct Tuning
	{
		std::string box = "slam";         // the attack box whose opening is the slam: its radius is the ring's
		std::string event = "SlamLanded"; // what the Director hears, at the spot on the ground
		DirectX::XMFLOAT4 color{ 1.0f, 0.55f, 0.2f, 1.0f };
		float feetLift = 0.05f;           // m above the feet the dust starts (the box's centre is up at the hands)
		int ringPoints = 16;              // bursts around the edge
		Burst middle{ 24, 1.5f, 2.0f, 6.0f, 0.25f, 0.5f, 0.3f };
		float middleRise = 0.3f;          // the middle burst's direction: up this much, so it rolls out mostly flat
		Burst edge{ 4, 0.25f, 3.0f, 6.0f, 0.25f, 0.45f, 0.3f };
		float edgeOutward = 0.3f;         // each edge burst goes up and leans out this much
	};

	// its "groundSlam" section (problems are logged with the file's name); no section = no slam
	void Read(const std::string& actorFile);
	bool IsOn() const { return m_on; }
	Tuning& GetTuning() { return m_tuning; }

	// the slam lands at `center` (only its x, z count) for a body standing at feetY, its ring `radius` wide.
	// No particles (no scene to show them): nothing at all, the Director included
	void Land(DirectX::XMFLOAT3 center, float feetY, float radius, ParticleSystem* particles, EventBoard* directorInbox,
		GameObject* source) const;

private:
	Tuning m_tuning;
	bool m_on = false;
};
