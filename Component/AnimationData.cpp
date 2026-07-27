#include "AnimationData.h"

void AnimationData::CreateAnimationDataFromAssimpAnimation(const aiScene* scene)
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

            DirectX::XMStoreFloat4x4(&thisFrame.localPose[ch->mNodeName.C_Str()], scale * rot * trans);
        }
        frames.push_back(thisFrame);
    }
}
