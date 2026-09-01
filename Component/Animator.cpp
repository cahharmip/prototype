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
	if (m_currentAnimationData.animationName != currentAnimation.animationName)
	{
		m_current_frame = 0.0f;
		m_currentAnimationData = currentAnimation;
	}
}

void Animator::Update(float deltatime)
{
	if (IsOverrideUpdate) return;

	if (m_currentAnimationData.frames.size() == 0) return;


	m_current_frame += playSpeed;

	auto& frameLocalPose = m_currentAnimationData.frames;

	auto* skeleton = owner->GetComponent<Skeleton>();
	if (skeleton != nullptr)
	{
		skeleton->ComputePose(frameLocalPose[(int)m_current_frame % frameLocalPose.size()].localPose, frameLocalPose[(int)m_current_frame % frameLocalPose.size()].modelSpacePose);
	}
}

void Animator::ForceUpdateAnimation(AnimationData* animation, int frame)
{
	if (animation->frames.size() == 0)
	{
		return;
	}

	auto& frameLocalPose = animation->frames;

	auto* skeleton = owner->GetComponent<Skeleton>();
	if (skeleton != nullptr)
	{
		skeleton->ComputePose(frameLocalPose[frame % frameLocalPose.size()].localPose, frameLocalPose[frame % frameLocalPose.size()].modelSpacePose);
	}
}