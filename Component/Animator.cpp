#include "Animator.h"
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

	float whole = std::floor(frame); //?: why floor but still float?
	if (frame - whole < 0.0001f) //why this magic number should we use epsilon instead?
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
	if (skeleton != nullptr)
	{
		skeleton->ComputePose(pose.localPose, pose.modelSpacePose);
	}
}