#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "MeshData.h"
#include "../Core/TimestepConfig.h"
#include <assimp/scene.h>

struct AnimationFrame
{
    std::unordered_map<std::string, BoneTransform> localPose;
    std::unordered_map<std::string, BoneTransform> modelSpacePose;
};

struct VectorKey 
{ 
    double time;
    DirectX::XMFLOAT3 value;
};

struct QuatKey
{
    double time;
    DirectX::XMFLOAT4 value;
};

struct BoneChannel
{
    std::string boneName;
    std::vector<VectorKey> positions;
    std::vector<QuatKey> rotations;
    std::vector<VectorKey> scales;
};

class AnimationData
{
public:
    std::string animationName;
    double duration = 0.0;        // length in timeline frames (Timeline are build from this)
    double durationSeconds = 0.0; // real length of the clip

    void CreateAnimationDataFromAssimpAnimation(const aiScene* scene, const MeshData* meshData = nullptr);
    // Same result as the Assimp path, from keys that are already in memory (.anim files from the animation editor)
    void CreateFromChannels(std::vector<BoneChannel> channels, double clipSeconds, const MeshData* meshData = nullptr);
    const AnimationFrame& GetBakedFrame(int frame) const;

    void SamplePose(double seconds, AnimationFrame& outPose) const;

    const AnimationFrame& SampleFrame(float frame, AnimationFrame& scratch) const;

    static void BlendPose(const AnimationFrame& a, const AnimationFrame& b, float weight, AnimationFrame& out);
    
    void ComputeModelSpacePose(AnimationFrame& frame) const;

    bool IsEmpty() const { return m_bakedFrames.empty(); }

private:
    void ComputeModelSpace(AnimationFrame& frame, const BoneNode* node, BoneTransform parent, const std::unordered_map<std::string, BoneTransform>& localPose) const;

    std::vector<BoneChannel> m_channels;
    std::vector<AnimationFrame> m_bakedFrames;
    const MeshData* m_meshData = nullptr;
};