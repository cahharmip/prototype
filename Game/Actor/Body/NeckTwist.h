#pragma once
#include <DirectXMath.h>
#include <string>

class Skeleton;

// The neck's counter-twist while a body tracks its target in a wind-up: each frame a tracking window turns the body,
// the neck turns back by the same amount (times share), so the head stays on the target. After the lock it eases back
// to 0, so the head follows the body into the strike. Its numbers are the actor file's "neckTwist" section; the F1
// panel edits them in memory.
class NeckTwist
{
public:
	struct Tuning
	{
		std::string bone = "mixamorig:Neck";
		DirectX::XMFLOAT3 axis{ 0.0f, 1.0f, 0.0f }; // neck-local axis that turns the head left / right
		float share = 1.0f;                         // 1 = cancel the whole body offset; flip the sign if the head turns the wrong way
		float returnDegreesPerSecond = 300.0f;      // after the lock: how fast the head follows the body
	};

	// its "neckTwist" section (problems are logged with the file's name); no section = no twist
	void Read(const std::string& actorFile);
	bool IsOn() const { return m_on; }
	Tuning& GetTuning() { return m_tuning; }

	void Keep() { m_trackedThisFrame = true; }                   // a tracking window ran this frame
	void Twist(float degrees) { m_degrees = degrees * m_tuning.share; } // the body turned this much toward the target
	// after the timeline ran this frame; the pose uses it next frame. Drops only the neck's own offset when done
	void Update(Skeleton& skeleton, float deltaTime);

private:
	Tuning m_tuning;
	bool m_on = false;
	float m_degrees = 0.0f;
	bool m_trackedThisFrame = false;
	bool m_applied = false;
};
