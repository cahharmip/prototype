#pragma once
#include "Component.h"
#include "AnimationData.h"
#include "MeshRenderer.h"
#include "../Core/ResourceManager.h"
#include "../Core/HitboxDebugRenderer.h"
#include "../Component/MeshData.h"

class Animator : public Component
{
public:
	~Animator() override = default;
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
	void ForceUpdateAnimation(AnimationData* animation, float frame);
	void SetCurrentAnimation(AnimationData& currentAnimation);
	void AddDebugRenderer(HitboxDebugRenderer* debugrenderer);
	void SetPlaySpeed(float newPlaySpeed) { playSpeed = newPlaySpeed; };
	void ApplyPose(const AnimationFrame& pose);

	void StartBlend(float frames);
	void AdvanceBlend(float frames) { if (m_blendTotal > 0.0f) m_blendDone += frames; }
	bool IsBlending() const { return m_blendTotal > 0.0f && m_blendDone < m_blendTotal; }
private:
	void BlendUpdate(float deltatime);

	const AnimationData* m_currentAnimation = nullptr;
	AnimationFrame m_pose;

	const AnimationFrame* m_lastApplied = nullptr;
	AnimationFrame m_blendFrom;
	AnimationFrame m_blended;
	float m_blendTotal = 0.0f;
	float m_blendDone = 0.0f;
	
	double m_current_time = 0.0;
	float playSpeed = 1.0f;
};