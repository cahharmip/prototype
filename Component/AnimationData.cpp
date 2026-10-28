#include "AnimationData.h"
#include <algorithm>
#include <cmath>

namespace
{
    //Index of the last key whose time is <= t
    template <class TKey>
    size_t FindKey(const std::vector<TKey>& keys, double t)
    {
        size_t i = 0;
        while (i + 1 < keys.size() && keys[i + 1].time <= t)
        {
            ++i;
        }
        return i;
    }

    template <class TKey>
    float KeyAlpha(const std::vector<TKey>& keys, size_t i, double t)
    {
        double span = keys[i + 1].time - keys[i].time;
        if (span <= 0.0) return 0.0f;
        return (float)std::clamp((t - keys[i].time) / span, 0.0, 1.0);
    }

    DirectX::XMFLOAT3 SampleVector(const std::vector<VectorKey>& keys, double t)
    {
        size_t i = FindKey(keys, t);
        if (i + 1 >= keys.size()) return keys[i].value;
        DirectX::XMVECTOR a = DirectX::XMLoadFloat3(&keys[i].value);
        DirectX::XMVECTOR b = DirectX::XMLoadFloat3(&keys[i + 1].value);
        DirectX::XMFLOAT3 out;
        DirectX::XMStoreFloat3(&out, DirectX::XMVectorLerp(a, b, KeyAlpha(keys, i, t)));
        return out;
    }

    DirectX::XMFLOAT4 SampleQuat(const std::vector<QuatKey>& keys, double t)
    {
        size_t i = FindKey(keys, t);
        if (i + 1 >= keys.size()) return keys[i].value;
        DirectX::XMVECTOR a = DirectX::XMLoadFloat4(&keys[i].value);
        DirectX::XMVECTOR b = DirectX::XMLoadFloat4(&keys[i + 1].value);
        DirectX::XMFLOAT4 out;
        DirectX::XMStoreFloat4(&out, DirectX::XMQuaternionSlerp(a, b, KeyAlpha(keys, i, t)));
        return out;
    }

}

void AnimationData::CreateAnimationDataFromAssimpAnimation(const aiScene* scene, const MeshData* meshData)
{
	const aiAnimation* anim = scene->mAnimations[0];
    m_meshData = meshData;

    double ticksPerSecond = anim->mTicksPerSecond > 0.0 ? anim->mTicksPerSecond : 30.0; //TODO: Fix Magic number
    durationSeconds = anim->mDuration / ticksPerSecond;
    duration = (std::max)(1.0, std::round(durationSeconds * TimestepConfig::kUpdatePerSecond));

    m_channels.clear();
    m_channels.reserve(anim->mNumChannels);
    for (unsigned int c = 0; c < anim->mNumChannels; c++)
    {
        const aiNodeAnim* ch = anim->mChannels[c];
        BoneChannel channel;
        channel.boneName = ch->mNodeName.C_Str();

        for (unsigned int k = 0; k < ch->mNumPositionKeys; k++)
        {
            const aiVectorKey& key = ch->mPositionKeys[k];
            channel.positions.push_back({ key.mTime / ticksPerSecond, {key.mValue.x, key.mValue.y, key.mValue.z}});
        }

        for (unsigned int k = 0; k < ch->mNumRotationKeys; k++)
        {
            const aiQuatKey& key = ch->mRotationKeys[k];
            channel.rotations.push_back({ key.mTime / ticksPerSecond, {key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w } });
        }

        for (unsigned int k = 0; k < ch->mNumScalingKeys; k++)
        {
            const aiVectorKey& key = ch->mScalingKeys[k];
            channel.scales.push_back({ key.mTime / ticksPerSecond, {key.mValue.x, key.mValue.y, key.mValue.z} });
        }
        m_channels.push_back(std::move(channel));
    }
    
    int frameCount = (int)duration;
    m_bakedFrames.clear();
    m_bakedFrames.resize(frameCount);
    for (int frame = 0; frame < frameCount; frame++)
    {
        SamplePose(frame * TimestepConfig::kSecondsPerUpdate, m_bakedFrames[frame]);
    }

    Debug::Log(L"AnimationData: " + std::to_wstring(durationSeconds) + L" s @ " + std::to_wstring(ticksPerSecond) + L" tps -> " + std::to_wstring((int)duration) + L" timeline frames\n");
}

void AnimationData::CreateFromChannels(std::vector<BoneChannel> channels, double clipSeconds, const MeshData* meshData)
{
    m_meshData = meshData;
    m_channels = std::move(channels);
    durationSeconds = clipSeconds;
    duration = (std::max)(1.0, std::round(durationSeconds * TimestepConfig::kUpdatePerSecond));

    int frameCount = (int)duration;
    m_bakedFrames.clear();
    m_bakedFrames.resize(frameCount);
    for (int frame = 0; frame < frameCount; frame++)
    {
        SamplePose(frame * TimestepConfig::kSecondsPerUpdate, m_bakedFrames[frame]);
    }

    Debug::Log(L"AnimationData: " + std::to_wstring(durationSeconds) + L" s -> " + std::to_wstring((int)duration) + L" timeline frames\n");
}

const AnimationFrame& AnimationData::GetBakedFrame(int frame) const
{
    int count = (int)m_bakedFrames.size();
    int index = frame % count;
    if (index < 0) index += count;
    return m_bakedFrames[index];
}

void AnimationData::SamplePose(double seconds, AnimationFrame& outPose) const
{
    double t = durationSeconds > 0.0 ? std::fmod(seconds, durationSeconds) : 0.0;
    if (t < 0.0) t += durationSeconds;

    outPose.localPose.clear();
    outPose.modelSpacePose.clear();

    for (const BoneChannel& ch : m_channels)
    {
        BoneTransform bone{};
        bone.position = ch.positions.empty() ? DirectX::XMFLOAT3{ 0.0f, 0.0f, 0.0f } : SampleVector(ch.positions, t);
        bone.rotation = ch.rotations.empty() ? DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 1.0f } : SampleQuat(ch.rotations, t);
        bone.scale    = ch.scales.empty() ? DirectX::XMFLOAT3{ 1.0f, 1.0f, 1.0f } : SampleVector(ch.scales, t);
        outPose.localPose[ch.boneName] = bone;
    }

    if (m_meshData != nullptr)
    {
        BoneTransform root{};
        root.position = { 0.0f, 0.0f, 0.0f };
        root.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
        root.scale = { 1.0f, 1.0f, 1.0f };
        ComputeModelSpace(outPose, &m_meshData->boneTree, root, outPose.localPose);
    }
}

const AnimationFrame& AnimationData::SampleFrame(float frame, AnimationFrame& scratch) const
{
    float whole = std::floor(frame);
    if (frame - whole < FLT_EPSILON) return GetBakedFrame((int)whole); // same shortcut as Animator::ForceUpdateAnimation
    SamplePose(frame * TimestepConfig::kSecondsPerUpdate, scratch);
    return scratch;
}

void AnimationData::BlendPose(const AnimationFrame& a, const AnimationFrame& b, float weight, AnimationFrame& out)
{
    out.localPose.clear();
    out.modelSpacePose.clear();
    for (const auto& poseA : a.localPose)
    {
        auto& ta = poseA.second;
        std::string bone = poseA.first;
        auto poseB = b.localPose.find(bone);
        if (poseB == b.localPose.end()) { out.localPose[poseA.first] = poseA.second; continue; }
        const BoneTransform& tb = poseB->second;
        BoneTransform t{};
        DirectX::XMStoreFloat3(&t.position, DirectX::XMVectorLerp(DirectX::XMLoadFloat3(&ta.position), DirectX::XMLoadFloat3(&tb.position), weight));
        DirectX::XMStoreFloat4(&t.rotation, DirectX::XMQuaternionNormalize(DirectX::XMQuaternionSlerp(DirectX::XMLoadFloat4(&ta.rotation), DirectX::XMLoadFloat4(&tb.rotation), weight)));
        DirectX::XMStoreFloat3(&t.scale, DirectX::XMVectorLerp(DirectX::XMLoadFloat3(&ta.scale), DirectX::XMLoadFloat3(&tb.scale), weight));
        out.localPose[bone] = t;
    }

    for (const auto& poseB : b.localPose)
    {
        if (a.localPose.find(poseB.first) == a.localPose.end()) out.localPose[poseB.first] = poseB.second;
    }
}

void AnimationData::ComputeModelSpacePose(AnimationFrame& frame) const
{
    frame.modelSpacePose.clear();
    if (m_meshData == nullptr) return;
    BoneTransform root{};
    root.position = { 0.0f, 0.0f, 0.0f };
    root.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
    root.scale = { 1.0f, 1.0f, 1.0f };
    ComputeModelSpace(frame, &m_meshData->boneTree, root, frame.localPose);
}

void AnimationData::ComputeModelSpace(AnimationFrame& frame, const BoneNode* node, BoneTransform parent, const std::unordered_map<std::string, BoneTransform>& localPose) const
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


