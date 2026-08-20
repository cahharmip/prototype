#include "Animator.h"
#include "../Core/GameObject.h"
#include "../Core/ResourceManager.h"
#include "../Core/HitboxDebugRenderer.h"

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

	AnimationData animation = m_currentAnimationData;
	if (animation.frames.size() == 0) return;
	for (int i = 0; i < MAX_BONES; i++)
	{
		DirectX::XMStoreFloat4x4(&m_animationBones.bones[i], DirectX::XMMatrixIdentity());
	}

	m_current_frame += playSpeed;

	auto& frameLocalPose = m_currentAnimationData.frames;
	TraverseBoneTree(&m_mesh->boneTree, DirectX::XMMatrixIdentity(), frameLocalPose[(int)m_current_frame % frameLocalPose.size()].localPose);
}

void Animator::ForceUpdateAnimation(AnimationData* animation, int frame)
{
	if (animation->frames.size() == 0)
	{
		return;
	}
	for (int i = 0; i < MAX_BONES; i++)
	{
		DirectX::XMStoreFloat4x4(&m_animationBones.bones[i], DirectX::XMMatrixIdentity());
	}

	auto& frameLocalPose = animation->frames;
	TraverseBoneTree(&m_mesh->boneTree, DirectX::XMMatrixIdentity(), frameLocalPose[frame].localPose);
}


void Animator::AddDebugRenderer(HitboxDebugRenderer* debugrenderer)
{
	m_debugRenderer = debugrenderer;
}

static void DebugBone(const BoneNode* node, DirectX::XMMATRIX world, DirectX::XMMATRIX boneParentWorld, HitboxDebugRenderer* debugRenderer)
{
	DirectX::XMFLOAT3 myPos, parentPos;
	DirectX::XMStoreFloat3(&myPos, world.r[3]);
	DirectX::XMStoreFloat3(&parentPos, boneParentWorld.r[3]);
	if (node->nodeName != "RootNode") debugRenderer->AddLine(parentPos, myPos, /*color*/{ 1,1,0,1 });
}

void Animator::BlendUpdate(float deltatime) //TODO
{
}

void Animator::TraverseBoneTree(const BoneNode* node, DirectX::XMMATRIX boneParentWorld, const std::unordered_map<std::string, DirectX::XMFLOAT4X4>& localPose)
{
	DirectX::XMMATRIX local = DirectX::XMMatrixIdentity();
	auto it = localPose.find(node->nodeName);
	if (it != localPose.end())
	{
		local = XMLoadFloat4x4(&it->second);
	}
	else
	{
		size_t pos = node->nodeName.find("_$AssimpFbx$");
		if (pos != std::string::npos)
		{
			std::string realBoneName = node->nodeName.substr(0, pos);
			if (localPose.find(realBoneName) != localPose.end())
				local = DirectX::XMMatrixIdentity();
			else
				local = XMLoadFloat4x4(&node->bindLocal);
		}
		else
		{
			local = XMLoadFloat4x4(&node->bindLocal);
		}
	}
	
	DirectX::XMMATRIX world = local * boneParentWorld;
	auto b = m_mesh->boneDictionary.find(node->nodeName);
	if (b != m_mesh->boneDictionary.end())
	{
		int idx = b->second.idx;
		assert(idx >= 0 && idx < MAX_BONES);
		XMStoreFloat4x4(&m_animationBones.bones[idx], XMLoadFloat4x4(&b->second.offsetMatrix) * world);
	}

	for (const auto& child : node->m_children)
		TraverseBoneTree(child.get(), world, localPose);
}

