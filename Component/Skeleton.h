#pragma once
#include "Component.h"
#include "MeshData.h"
#include "../Core/HitboxDebugRenderer.h"

class Skeleton : public Component
{
public:
	Skeleton() = default;
	~Skeleton() override = default;
	void BindMesh(const MeshData* meshData); //must called first
	void Init(ID3D11Device* device) override;
	void ComputePose(const std::unordered_map<std::string, BoneTransform>& localPose = {}, const std::unordered_map<std::string, BoneTransform>& bakePose = {});
	DirectX::XMMATRIX GetBoneWorldTransform(std::string name);
	const BoneConstantBufferData& GetBoneConstantBufferData() const { return m_boneCBData; };
	void AddDebugRenderer(HitboxDebugRenderer* debugrenderer) { m_debugRenderer = debugrenderer; }

	// Extra per-bone local offset applied on top of whatever animation is currently playing (see ComputeWithLocalPoseAndOffset).
	void SetBoneOffset(const std::string& boneName, const BoneTransform& offset);
	void ClearBoneOffsets();
	void RemoveBoneOffset(const std::string& boneName); // remove ONE bone's offset; back to the baked pose when none are left

private:
	void ClearBoneWorldTransform();
	void ClearBoneConstantBuffer();
	void ComputeWithLocalPoseAndOffset(const BoneNode* node, DirectX::XMMATRIX parentModelSpace, const std::unordered_map<std::string, BoneTransform>& localPose);
	void ComputeWithBakedPose(const std::unordered_map<std::string, BoneTransform>& bakePose = {});
	void WriteBoneResult(const std::string& nodeName, DirectX::XMMATRIX modelSpace);


	const MeshData* m_meshData = nullptr;
	BoneConstantBufferData m_boneCBData{}; //Send to GPU
	std::unordered_map<std::string, BoneTransform> m_boneOffset;
	bool isSetOffset = false;
	std::unordered_map<std::string, DirectX::XMFLOAT4X4> m_boneModelTransform;
	HitboxDebugRenderer* m_debugRenderer = nullptr;
};