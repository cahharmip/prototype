#include "Animator.h"
#include <algorithm>
#include "../Core/GameObject.h"
#include "../Core/ResourceManager.h"
#include "../Core/HitboxDebugRenderer.h"
#include "../Component/Skeleton.h"

void Animator::Init(ID3D11Device* device)
{
}

void Animator::SetCurrentAnimation(AnimationData& currentAnimation)
{
	if (m_currentAnimation != &currentAnimation)
	{
		m_current_time = 0.0f;
		m_currentAnimation = &currentAnimation;
	}
}

void Animator::Update(float deltatime)
{

	if (m_currentAnimation == nullptr || m_currentAnimation->IsEmpty()) return;

	m_current_time += deltatime * playSpeed;
	m_currentAnimation->SamplePose(m_current_time, m_pose);
	ApplyPose(m_pose);
}

void Animator::ForceUpdateAnimation(AnimationData* animation, float frame)
{
	if (animation == nullptr || animation->IsEmpty())
	{
		return;
	}

	float whole = std::floor(frame);
	if (frame - whole < 0.0001f)
	{
		ApplyPose(animation->GetBakedFrame((int)whole));
		return;
	}

	animation->SamplePose(frame * TimestepConfig::kSecondsPerUpdate, m_pose);
	ApplyPose(m_pose);
}

void Animator::ApplyPose(const AnimationFrame& pose)
{
	auto* skeleton = owner->GetComponent<Skeleton>();
	if (skeleton == nullptr) return;

	if (IsBlending())
	{
		float t = std::clamp(m_blendDone / m_blendTotal, 0.0f, 1.0f);
		t = t * t * (3.0f - 2.0f * t);
		AnimationData::BlendPose(m_blendFrom, pose, t, m_blended);
		skeleton->ComputePose(m_blended.localPose);
		m_lastApplied = &m_blended;
		return;
	}
	skeleton->ComputePose(pose.localPose, pose.modelSpacePose);
	m_lastApplied = &pose;
}

void Animator::StartBlend(float frames)
{
	if (m_lastApplied == nullptr || frames <= 0.0f || m_lastApplied->localPose.empty())
	{
		m_blendTotal = 0.0f;
		return;
	}
	m_blendFrom = *m_lastApplied;
	m_blendTotal = frames;
	m_blendDone = 0.0f;
}