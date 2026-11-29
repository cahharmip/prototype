#include "Skeleton.h"
#include "../Core/GameObject.h"

void Skeleton::BindMesh(const MeshData* meshData)
{
	m_meshData = meshData;
	m_parentOf.clear(); // another tree
}

void Skeleton::Init(ID3D11Device* device)
{

}

DirectX::XMMATRIX Skeleton::GetBoneWorldTransform(std::string name)
{
	auto it = m_boneModelTransform.find(name);
	if (it == m_boneModelTransform.end())
	{
		return DirectX::XMMatrixIdentity();
	}
	return DirectX::XMLoadFloat4x4(&it->second) * owner->transform->GetWorldMatrix();
}

namespace
{
	// the parent is found by walking the tree, so a tree built without parent links still answers
	const BoneNode* FindParentNode(const BoneNode* node, const std::string& name)
	{
		for (const auto& child : node->m_children)
		{
			if (child->nodeName == name) return node;
			if (const BoneNode* found = FindParentNode(child.get(), name)) return found;
		}
		return nullptr;
	}
}

DirectX::XMMATRIX Skeleton::GetParentWorldTransform(const std::string& name)
{
	auto cached = m_parentOf.find(name);
	if (cached == m_parentOf.end())
		cached = m_parentOf.emplace(name, m_meshData != nullptr ? FindParentNode(&m_meshData->boneTree, name) : nullptr).first;
	const BoneNode* parent = cached->second;
	if (parent == nullptr || m_boneModelTransform.find(parent->nodeName) == m_boneModelTransform.end())
		return owner->transform->GetWorldMatrix();
	return GetBoneWorldTransform(parent->nodeName);
}

void Skeleton::SetBoneOffset(const std::string& boneName, const BoneTransform& offset)
{
	m_boneOffset[boneName] = offset;
	isSetOffset = true;
}

void Skeleton::ClearBoneOffsets()
{
	m_boneOffset.clear();
	isSetOffset = false;
}

void Skeleton::RemoveBoneOffset(const std::string& boneName)
{
	m_boneOffset.erase(boneName);
	isSetOffset = !m_boneOffset.empty();
}

void Skeleton::ComputePose(const std::unordered_map<std::string, BoneTransform>& localPose, const std::unordered_map<std::string, BoneTransform>& bakePose)
{
	ClearBoneWorldTransform();
	ClearBoneConstantBuffer();

	if (localPose.empty() && bakePose.empty())
	{
		//show model as it is.
	}
	else
	{
		if (!isSetOffset && !bakePose.empty())
		{
			ComputeWithBakedPose(bakePose);
		}
		else
		{
			ComputeWithLocalPoseAndOffset(&m_meshData->boneTree, DirectX::XMMatrixIdentity(), localPose);
		}
	}
}

void Skeleton::ComputeWithLocalPoseAndOffset(const BoneNode* node, DirectX::XMMATRIX parentModelSpace, const std::unordered_map<std::string, BoneTransform>& localPose) //localPose * offset * world
{
	DirectX::XMMATRIX local = DirectX::XMMatrixIdentity();
	std::string nodeName = node->nodeName;
	auto localIt = localPose.find(nodeName);
	if (localIt != localPose.end())
	{
		auto offsetIt = m_boneOffset.find(nodeName);
		if (offsetIt != m_boneOffset.end())
		{
			DirectX::XMVECTOR localScale = DirectX::XMLoadFloat3(&localIt->second.scale);
			DirectX::XMVECTOR localRotation = DirectX::XMLoadFloat4(&localIt->second.rotation);
			DirectX::XMVECTOR localPosition = DirectX::XMLoadFloat3(&localIt->second.position);
			DirectX::XMVECTOR offsetScale = DirectX::XMLoadFloat3(&offsetIt->second.scale);
			DirectX::XMVECTOR offsetRotation = DirectX::XMLoadFloat4(&offsetIt->second.rotation);
			DirectX::XMVECTOR offsetPosition = DirectX::XMLoadFloat3(&offsetIt->second.position);

			DirectX::XMVECTOR finalScale = DirectX::XMVectorMultiply(localScale, offsetScale);
			DirectX::XMVECTOR finalRotation = DirectX::XMQuaternionMultiply(localRotation, offsetRotation);
			DirectX::XMVECTOR finalPosition = DirectX::XMVectorAdd(localPosition, offsetPosition);

			DirectX::XMMATRIX scaleM = DirectX::XMMatrixScalingFromVector(finalScale);
			DirectX::XMMATRIX rotM = DirectX::XMMatrixRotationQuaternion(finalRotation);
			DirectX::XMMATRIX transM = DirectX::XMMatrixTranslationFromVector(finalPosition);

			local = scaleM * rotM * transM;
		}
		else
		{
			DirectX::XMMATRIX localScale = DirectX::XMMatrixScaling(localIt->second.scale.x, localIt->second.scale.y, localIt->second.scale.z);

			DirectX::XMVECTOR localRotationQuat = DirectX::XMLoadFloat4(&localIt->second.rotation);
			DirectX::XMMATRIX localRotation = DirectX::XMMatrixRotationQuaternion(localRotationQuat);

			DirectX::XMMATRIX localPosition = DirectX::XMMatrixTranslation(localIt->second.position.x, localIt->second.position.y, localIt->second.position.z);

			local = localScale * localRotation * localPosition;
		}
	}
	else
	{
		size_t pos = node->nodeName.find("_$AssimpFbx$");
		if (pos != std::string::npos)
		{
			std::string realBoneName = node->nodeName.substr(0, pos);
			if (localPose.find(realBoneName) == localPose.end())
				local = XMLoadFloat4x4(&node->bindLocal);
		}
		else
		{
			local = XMLoadFloat4x4(&node->bindLocal);
		}
	}

	DirectX::XMMATRIX modelSpace = local * parentModelSpace;

	WriteBoneResult(nodeName, modelSpace);

	for (const auto& child : node->m_children)
	{
		ComputeWithLocalPoseAndOffset(child.get(), modelSpace, localPose);
	}
}

void Skeleton::ComputeWithBakedPose(const std::unordered_map<std::string, BoneTransform>& bakePose) //bakePose * world
{
	for (auto& bone : bakePose)
	{
		DirectX::XMMATRIX modelScale = DirectX::XMMatrixScaling(bone.second.scale.x, bone.second.scale.y, bone.second.scale.z);

		DirectX::XMVECTOR modelRotationQuat = DirectX::XMLoadFloat4(&bone.second.rotation);
		DirectX::XMMATRIX modelRotation = DirectX::XMMatrixRotationQuaternion(modelRotationQuat);

		DirectX::XMMATRIX modelPosition = DirectX::XMMatrixTranslation(bone.second.position.x, bone.second.position.y, bone.second.position.z);

		DirectX::XMMATRIX modelTransform = modelScale * modelRotation * modelPosition;

		DirectX::XMMATRIX modelSpace = modelTransform;

		WriteBoneResult(bone.first, modelSpace);
	}
}

void Skeleton::WriteBoneResult(const std::string& nodeName, DirectX::XMMATRIX modelSpace)
{
	DirectX::XMStoreFloat4x4(&m_boneModelTransform[nodeName], modelSpace);

	auto it = m_meshData->boneDictionary.find(nodeName);
	if (it != m_meshData->boneDictionary.end())
	{
		int idx = it->second.idx;
		assert(idx >= 0 && idx < MAX_BONES);
		DirectX::XMStoreFloat4x4(&m_boneCBData.bones[it->second.idx], DirectX::XMLoadFloat4x4(&it->second.offsetMatrix) * modelSpace);
	}
}

void Skeleton::ClearBoneWorldTransform()
{
	for (auto& it : m_meshData->boneDictionary)
	{
		DirectX::XMStoreFloat4x4(&m_boneModelTransform[it.first], DirectX::XMMatrixIdentity());
	}
}

void Skeleton::ClearBoneConstantBuffer()
{
	for (int i = 0; i < MAX_BONES; i++)
	{
		DirectX::XMStoreFloat4x4(&m_boneCBData.bones[i], DirectX::XMMatrixIdentity());
	}
}

static void DebugBone(const BoneNode* node, DirectX::XMMATRIX world, DirectX::XMMATRIX boneParentWorld, HitboxDebugRenderer* debugRenderer)
{
	DirectX::XMFLOAT3 myPos, parentPos;
	DirectX::XMStoreFloat3(&myPos, world.r[3]);
	DirectX::XMStoreFloat3(&parentPos, boneParentWorld.r[3]);
	if (node->nodeName != "RootNode") debugRenderer->AddLine(parentPos, myPos, /*color*/{ 1,1,0,1 });
}