#pragma once
#include <functional>
#include <vector>
#include "ITimelineTrack.h"
#include "AnimationData.h"
#include "Animator.h"

class BlendSpaceTrack : public ITimelineTrack
{
public:
	using ParamFunc = std::function<DirectX::XMFLOAT2()>;

	BlendSpaceTrack(Animator* animator, ParamFunc param);
	~BlendSpaceTrack() override = default;

	void AddSample(const AnimationData* clip, DirectX::XMFLOAT2 direction, float speed, int cycles = 1, float phaseOffset = 0.0f, bool reverse = false);

	void UpdateAt(float frame) override;
	void Reset() override { m_lastFrame = -1.0f; }

	void SetTargetSpeed(float speed) { m_targetSpeed = speed; }

	float& DirectionSmoothing() { return m_directionSmoothing; }
	float GetSpeed() const { return m_targetSpeed > 0.0f ? m_targetSpeed : m_speed; }
	float GetPlayRate() const { return m_playRate; }
	float GetPhase() const { return m_phase; }
private:
	struct Sample
	{
		const AnimationData* clip = nullptr;
		float angle = 0.0f;
		float speed = 0.0f;
		int cycles = 1;
		float phaseOffset = 0.0f;
		bool reverse = false;
	};

	void ComputeWeights(float angle, std::vector<float>& weights) const;
	DirectX::XMFLOAT2 Velocity(const Sample& s) const;

	Animator* m_animator = nullptr;
	ParamFunc m_param;
	std::vector<Sample> m_samples;
	std::vector<float> m_weights;
	std::vector<AnimationFrame> m_scratch;
	AnimationFrame m_blendA;
	AnimationFrame m_blendB;
	float m_angle = 0.0f;
	float m_phase = 0.0f;
	float m_cycleCount = 0.0f;
	float m_speed = 0.0f;
	float m_lastFrame = -1.0f;
	float m_targetSpeed = 0.0f;
	float m_directionSmoothing = 10.0f;
	float m_playRate = 1.0f;
};
