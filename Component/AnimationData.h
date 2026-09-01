#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "MeshData.h"
#include <assimp/scene.h>

struct AnimationFrame
{
    std::unordered_map<std::string, BoneTransform> localPose;
    std::unordered_map<std::string, BoneTransform> modelSpacePose;
};

class AnimationData
{
public:
    std::string animationName;
    std::vector<AnimationFrame> frames;
    double duration = 0.0;
    void CreateAnimationDataFromAssimpAnimation(const aiScene* scene, const MeshData* meshData = nullptr);
private:
    void ComputeModelSpace(AnimationFrame& frame, const BoneNode* node, BoneTransform parent, const std::unordered_map<std::string, BoneTransform>& localPose);
};