#pragma once
#include "Component.h"
#include "AnimationData.h"
#include "Mesh.h"
#include "../Core/ResourceManager.h"
#include "../Core/HitboxDebugRenderer.h"
#include "../Component/MeshData.h"

class Animator : public Component
{
public:
	~Animator() override = default;
	void Init(ID3D11Device* device) override;
	void SetMeshData(const MeshData* meshData) { m_mesh = meshData; }
	void Update(float deltatime) override;
	void ForceUpdateAnimation(AnimationData* animation, int frame);
	void SetCurrentAnimation(AnimationData& currentAnimation);
	const BoneConstantBufferData& GetAnimationBone() const { return m_animationBones; };
	void AddDebugRenderer(HitboxDebugRenderer* debugrenderer);
	void SetPlaySpeed(float newPlaySpeed) { playSpeed = newPlaySpeed; };
	bool IsOverrideUpdate = false;
private:
	void BlendUpdate(float deltatime);//TODO
	void TraverseBoneTree(const BoneNode* nodeName, DirectX::XMMATRIX boneParentWorld, const std::unordered_map<std::string, DirectX::XMFLOAT4X4>& localPose);

	AnimationData m_currentAnimationData;
	BoneConstantBufferData m_animationBones;
	HitboxDebugRenderer* m_debugRenderer;
	float m_current_frame = 0.0f;
	float playSpeed = 1.0f;
	const MeshData* m_mesh;
};