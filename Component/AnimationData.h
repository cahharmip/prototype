#pragma once
#include "../../pch.h"
#include <assimp/scene.h>

struct AnimationFrame
{
    std::unordered_map<std::string, DirectX::XMFLOAT4X4> localPose;
};

class AnimationData
{
public:
    std::string animationName;
    std::vector<AnimationFrame> frames;
    double duration = 0.0;
    void CreateAnimationDataFromAssimpAnimation(const aiScene* scene);
};