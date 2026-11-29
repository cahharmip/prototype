#pragma once
#include "CameraTuning.h"
#include <DirectXMath.h>
#include <vector>

class GameObject;

// The lock-on framing's reaction layer: framing profiles from camera.json, played by the Director's camera.Frame(id).
// It only says how far to move the steady framing (back / up / look height, a lean toward an attack box); the rig
// applies that before its framing springs, so the shot still frames both fighters and the move basis is untouched.
//   Playing a profile lets every other running one go: it fades out from the weight it has now while the new one
//   fades in, and their offsets add by weight (the reaction hands over without a step). Playing the one already
//   running holds it again from the weight it has. Real seconds throughout, like the rest of the camera.
class FramingLayer
{
public:
	struct Offsets
	{
		float back = 0.0f, up = 0.0f, lookUp = 0.0f; // m, added to the lock-on framing
		float limbShare = 0.0f;                      // 0..1 of the lean toward the subject's open attack box
	};

	// subject: whose open attack box a profile with a limbShare leans toward (the hit's attacker / the event's source)
	void Play(const CameraTuning::FramingProfile& profile, const GameObject* subject);
	// the moment it was for is over (the blow went live, the attack ended): it fades out from where it is now. The
	// hold is only a safety for a release that never comes; it runs on real time, the moment on the enemy's
	void Release(const std::string& id);
	void Update(float realDeltaTime);
	Offsets Evaluate() const;
	// the point the lean goes to: the subject's open attack box now, else the last one seen (a box that closes while the
	// profile fades out must not pull the point back in one frame). False = none seen since the layer went quiet.
	bool LimbPoint(DirectX::XMFLOAT3& out);
	int Running() const { return (int)m_running.size(); }

private:
	struct Run
	{
		CameraTuning::FramingProfile profile;
		float time = 0.0f;           // real seconds since it started (or since it was held again)
		float releasedAt = -1.0f;    // time it was let go; < 0 = not let go
		float releasedWeight = 0.0f; // its weight then: the fade out starts from there
	};
	static float Weight(const Run& run);
	static bool Over(const Run& run);

	std::vector<Run> m_running;
	const GameObject* m_subject = nullptr;
	DirectX::XMFLOAT3 m_limb{};
	bool m_hasLimb = false;
};
