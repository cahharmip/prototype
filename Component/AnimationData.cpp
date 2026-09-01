#include "AnimationData.h"

void AnimationData::CreateAnimationDataFromAssimpAnimation(const aiScene* scene, const MeshData* meshData)
{
	auto m_currentAnimation = scene->mAnimations[0];
    duration = m_currentAnimation->mDuration;
    for (int frame = 0; frame < duration; frame++)
    {
        AnimationFrame thisFrame{};
        for (unsigned int c = 0; c < m_currentAnimation->mNumChannels; c++)
        {
            const aiNodeAnim* ch = m_currentAnimation->mChannels[c];

            const aiQuaternion& q = ch->mRotationKeys[frame % ch->mNumRotationKeys].mValue;
            const aiVector3D& p = ch->mPositionKeys[frame % ch->mNumPositionKeys].mValue;
            const aiVector3D& s = ch->mScalingKeys[frame % ch->mNumScalingKeys].mValue;

            DirectX::XMMATRIX scale = DirectX::XMMatrixScaling(s.x, s.y, s.z);
            DirectX::XMMATRIX rot = DirectX::XMMatrixRotationQuaternion(DirectX::XMVectorSet(q.x, q.y, q.z, q.w));
            DirectX::XMMATRIX trans = DirectX::XMMatrixTranslation(p.x, p.y, p.z);

            BoneTransform boneSRT{};
            boneSRT.scale = { s.x, s.y, s.z };
            boneSRT.rotation = { q.x, q.y, q.z, q.w };
            boneSRT.position = { p.x, p.y, p.z };

            thisFrame.localPose[ch->mNodeName.C_Str()] = boneSRT;
        }
        BoneTransform root{};
        root.position = { 0.0f, 0.0f, 0.0f };
        root.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
        root.scale = { 1.0f, 1.0f, 1.0f };
        if (meshData != nullptr)
        {
            ComputeModelSpace(thisFrame, &meshData->boneTree, root, thisFrame.localPose);
        }
        frames.push_back(thisFrame);
    }
}

void AnimationData::ComputeModelSpace(AnimationFrame& frame, const BoneNode* node, BoneTransform parent, const std::unordered_map<std::string, BoneTransform>& localPose)
{
    BoneTransform local{};
    auto it = localPose.find(node->nodeName);
    if (it != localPose.end())
    {
        local = it->second;
    }
    else
    {
        size_t pos = node->nodeName.find("_$AssimpFbx$");
        if (pos != std::string::npos)
        {
            std::string realBoneName = node->nodeName.substr(0, pos);
            if (localPose.find(realBoneName) != localPose.end())
            {
                local.position = { 0.0f, 0.0f, 0.0f };
                local.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
                local.scale = { 1.0f, 1.0f, 1.0f };
            }
            else
            {
                DirectX::XMVECTOR scale, rot, pos;
                DirectX::XMMatrixDecompose(&scale, &rot, &pos, XMLoadFloat4x4(&node->bindLocal));
                DirectX::XMStoreFloat3(&local.scale, scale);
                DirectX::XMStoreFloat4(&local.rotation, rot);
                DirectX::XMStoreFloat3(&local.position, pos);
            }
        }
        else
        {
            DirectX::XMVECTOR scale, rot, pos;
            DirectX::XMMatrixDecompose(&scale, &rot, &pos, XMLoadFloat4x4(&node->bindLocal));
            DirectX::XMStoreFloat3(&local.scale, scale);
            DirectX::XMStoreFloat4(&local.rotation, rot);
            DirectX::XMStoreFloat3(&local.position, pos);
        }
    }

    BoneTransform& bt = frame.modelSpacePose[node->nodeName];
    DirectX::XMVECTOR parentRot = XMLoadFloat4(&parent.rotation);
    DirectX::XMVECTOR parentScale = XMLoadFloat3(&parent.scale);
    DirectX::XMVECTOR parentPos = XMLoadFloat3(&parent.position);
    DirectX::XMVECTOR localPos = XMLoadFloat3(&local.position);
    DirectX::XMVECTOR localRot = XMLoadFloat4(&local.rotation);
    DirectX::XMVECTOR localScale = XMLoadFloat3(&local.scale);

    DirectX::XMVECTOR modelRot = DirectX::XMQuaternionMultiply(localRot, parentRot);

    DirectX::XMVECTOR modelScale = DirectX::XMVectorMultiply(localScale, parentScale);

    DirectX::XMVECTOR scaledPos = DirectX::XMVectorMultiply(localPos, parentScale);
    DirectX::XMVECTOR rotatedPos = DirectX::XMVector3Rotate(scaledPos, parentRot);
    DirectX::XMVECTOR modelPos = DirectX::XMVectorAdd(rotatedPos, parentPos);

    DirectX::XMStoreFloat3(&bt.position, modelPos);
    DirectX::XMStoreFloat4(&bt.rotation, modelRot);
    DirectX::XMStoreFloat3(&bt.scale, modelScale);

    for (const auto& child : node->m_children)
    {
        ComputeModelSpace(frame, child.get(), bt, localPose);
    }
}


