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

	// Crossfade from the pose shown last into whatever ApplyPose gets next, over `frames` frames (TimelinePlaylist
	// calls it when it changes timeline). AdvanceBlend moves it on: 0 in hit stop, the time scale in slow motion.
	void StartBlend(float frames);
	void AdvanceBlend(float frames) { if (m_blendTotal > 0.0f) m_blendDone += frames; }
	bool IsBlending() const { return m_blendTotal > 0.0f && m_blendDone < m_blendTotal; }
private:
	void BlendUpdate(float deltatime);//TODO

	const AnimationData* m_currentAnimation = nullptr;
	AnimationFrame m_pose;

	const AnimationFrame* m_lastApplied = nullptr; // baked frames / track scratch poses / m_blended: all outlive a frame
	AnimationFrame m_blendFrom;                     // snapshot taken by StartBlend
	AnimationFrame m_blended;
	float m_blendTotal = 0.0f;
	float m_blendDone = 0.0f;
	
	double m_current_time = 0.0;
	float playSpeed = 1.0f;
};