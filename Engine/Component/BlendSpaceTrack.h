#pragma once
#include <functional>
#include <vector>
#include "ITimelineTrack.h"
#include "AnimationData.h"
#include "Animator.h"

// Directional blend space: looping clips placed around a circle by the direction they move in (x = right,
// y = forward, in the character's own frame), e.g. forward / left / back / right. Each frame it reads a 2D
// parameter (where the character is moving, relative to where it faces), blends the two clips on either side
// of that direction by angle, and applies the pose.
//
// All clips play at the SAME phase (0..1 of a cycle), so their steps line up; the cycle length is blended by
// the same weights. GetSpeed() gives the blended ground speed, so the game can move the character exactly as
// fast as the feet step (no sliding).
//
// Put it alone in a looping Timeline; the phase advances with the timeline's own frame (hit stop stops it,
// slow motion slows it).
class BlendSpaceTrack : public ITimelineTrack
{
public:
	using ParamFunc = std::function<DirectX::XMFLOAT2()>; // (right, forward); length 0 = keep the last direction

	BlendSpaceTrack(Animator* animator, ParamFunc param);
	~BlendSpaceTrack() override = default;

	// direction: where this clip moves the character (its own frame); speed: metres per second of its steps.
	// cycles: how many step cycles (left + right step) the clip holds, so clips of 1 and 2 cycles step together.
	// phaseOffset: 0..1 of a cycle, shifts the clip so its left foot lands when the others' does.
	// reverse: play it backwards (a walk-back clip reversed = a walk forward at the same speed)
	void AddSample(const AnimationData* clip, DirectX::XMFLOAT2 direction, float speed, int cycles = 1, float phaseOffset = 0.0f, bool reverse = false);

	void UpdateAt(float frame) override;
	void Reset() override { m_lastFrame = -1.0f; }

	// Move at this speed (m/s) whatever the clips' own pace: the steps play faster / slower to match it, so the
	// feet stay planted. <= 0 = the clips' own blended speed.
	void SetTargetSpeed(float speed) { m_targetSpeed = speed; }

	// The direction the blend uses eases toward the input instead of jumping with it (a digital W -> W+D is a 45
	// degree jump in one frame, which jumped the weights 100/0 -> 50/50 and popped the pose). 1/s of an exponential
	// approach; 0 = follow the input at once. Restarting the timeline starts at the input.
	float& DirectionSmoothing() { return m_directionSmoothing; }
	float GetSpeed() const { return m_targetSpeed > 0.0f ? m_targetSpeed : m_speed; }
	float GetPlayRate() const { return m_playRate; }
	float GetPhase() const { return m_phase; }
private:
	struct Sample
	{
		const AnimationData* clip = nullptr;
		float angle = 0.0f; // radians, atan2(right, forward): 0 = forward, +pi/2 = right
		float speed = 0.0f;
		int cycles = 1;
		float phaseOffset = 0.0f;
		bool reverse = false;
	};

	void ComputeWeights(float angle, std::vector<float>& weights) const;
	DirectX::XMFLOAT2 Velocity(const Sample& s) const; // (right, forward) * speed

	Animator* m_animator = nullptr;
	ParamFunc m_param;
	std::vector<Sample> m_samples;
	std::vector<float> m_weights;
	std::vector<AnimationFrame> m_scratch;
	AnimationFrame m_blendA;
	AnimationFrame m_blendB;
	float m_angle = 0.0f;
	float m_phase = 0.0f;     // 0..1 within one step cycle
	float m_cycleCount = 0.0f; // cycles played (wraps at 840 = a multiple of every cycles value up to 8)
	float m_speed = 0.0f;
	float m_lastFrame = -1.0f;
	float m_targetSpeed = 0.0f;
	float m_directionSmoothing = 10.0f; // ~90% of a direction change in 0.23 s
	float m_playRate = 1.0f;
};
