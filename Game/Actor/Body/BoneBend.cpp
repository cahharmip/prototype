#include "BoneBend.h"
#include "../../../Engine/Component/Skeleton.h"
#include "../../../Engine/Library/imgui/imgui.h"
#include "../../../Engine/pch.h"
#include "../../Data/DataReader.h"
#include <cfloat>

namespace
{
	// a lean past 90 degrees folds the spine over
	constexpr float kDegreesMax = 90.0f;
	// a flinch shorter than a few frames never shows; longer than a second overlaps the next hits of a combo
	constexpr float kFlinchSecondsMin = 0.05f, kFlinchSecondsMax = 1.0f;
	// a bend longer than its clip would be cut by the clip's end anyway; the countered clip is 120 frames long
	constexpr int kHurtMaxFrames = 240, kCounteredMaxFrames = 120;
	constexpr float kShareMax = 2.0f;
}

void BoneBend::Read(DataReader& section)
{
	{
		DataReader kinds = section.Child("kinds");
		DataReader flinch = kinds.Child("flinch");
		flinch.Number("seconds", m_flinchSeconds, kFlinchSecondsMin, kFlinchSecondsMax);
		DataReader hurt = kinds.Child("hurt");
		hurt.Whole("frames", m_hurtFrames, 1, kHurtMaxFrames);
		hurt.Whole("riseFrames", m_hurtRiseFrames, 0, kHurtMaxFrames - 1);
		if (m_hurtRiseFrames >= m_hurtFrames)
		{
			hurt.Problems().Warn(hurt.Where() + ".riseFrames must be below frames (the bend has to settle after it peaks): used " + std::to_string(m_hurtFrames - 1));
			m_hurtRiseFrames = m_hurtFrames - 1;
		}
		DataReader countered = kinds.Child("countered");
		countered.Whole("frames", m_counteredFrames, 1, kCounteredMaxFrames);
	}
	m_bones.clear();
	for (DataReader& entry : section.Items("bones"))
	{
		if (!entry.IsObject()) { entry.Problems().Warn(entry.Where() + " is not an object: left out"); continue; }
		BendBone bendBone;
		entry.Text("bone", bendBone.bone);
		entry.Text("role", bendBone.roleId);
		entry.Number("share", bendBone.share, 0.0f, kShareMax);
		bendBone.role = BendRoles::Find(bendBone.roleId);
		DataReader degrees = entry.Child("degrees");
		for (int from = 0; from < (int)HitReaction::From::Count; ++from)
		{
			DataReader row = degrees.Child(HitReaction::FromName((HitReaction::From)from));
			for (int kind = 0; kind < (int)HitReaction::Kind::Count; ++kind)
				row.Number(HitReaction::KindName((HitReaction::Kind)kind), bendBone.degrees.values[from][kind], 0.0f, kDegreesMax);
		}
		if (bendBone.bone.empty()) { entry.Problems().Warn(entry.Where() + ": \"bone\" is needed: left out"); continue; }
		if (bendBone.role == nullptr) { entry.Problems().Warn(entry.Where() + ".role = \"" + bendBone.roleId + "\" is no bend role (tip, twist, snap): left out"); continue; }
		m_bones.push_back(bendBone);
	}
}

void BoneBend::Start(const BodyBlow& blow, HitReaction::Kind kind)
{
	const HitReaction::Lean lean = HitReaction::Read(blow.push, blow.victimYawDegrees);
	m_lean[(int)kind] = lean;
	if (kind == HitReaction::Kind::Flinch) m_flinchTime = 0.0f;
	Debug::Log(L"BoneBend : " + Debug::ToWideString(HitReaction::KindName(kind)) + L" away from the hit from " +
		Debug::ToWideString(HitReaction::FromName(lean.from)) + L"\n");
}

void BoneBend::Apply(const BodyReactionFrame& frame)
{
	if (m_flinchTime < 0.0f || frame.skeleton == nullptr) return;
	// a reaction clip bends the same bones on its own track: let it have them
	if (frame.isReactionClipPlaying)
	{
		m_flinchTime = -1.0f;
		return;
	}
	// a hit stop shows the frozen moment at the full lean; the flinch eases off once time runs again
	if (!frame.isHeld) m_flinchTime += frame.deltaTime;
	const float progress = m_flinchTime / m_flinchSeconds;
	if (progress >= 1.0f)
	{
		m_flinchTime = -1.0f;
		ClearBones(*frame.skeleton); // only its own bones: another offset (the neck's tracking twist) may still be on
		return;
	}
	Pose(*frame.skeleton, HitReaction::Kind::Flinch, progress);
}

void BoneBend::ApplyClip(Skeleton& skeleton, HitReaction::Kind kind, float progress)
{
	Pose(skeleton, kind, progress);
}

int BoneBend::ClipFrames(HitReaction::Kind kind) const
{
	if (kind == HitReaction::Kind::Hurt) return m_hurtFrames;
	if (kind == HitReaction::Kind::Countered) return m_counteredFrames;
	return 0;
}

void BoneBend::Pose(Skeleton& skeleton, HitReaction::Kind kind, float progress) const
{
	const HitReaction::Lean& lean = m_lean[(int)kind];
	// the stagger rises to full over its first frames (a push, not a pose that is just there); the others snap in.
	// Then ease-out: settle back to neutral
	const float rise = kind == HitReaction::Kind::Hurt && m_hurtFrames > 0 ? (float)m_hurtRiseFrames / (float)m_hurtFrames : 0.0f;
	const float settle = progress < rise ? 0.0f : (progress - rise) / (1.0f - rise);
	const float easedOut = progress < rise ? progress / rise : (1.0f - settle) * (1.0f - settle);

	// up x push: tipping about it leans the bone's top the way the blow carries it, whatever the clip's pose
	const DirectX::XMVECTOR worldAxis = DirectX::XMVectorSet(lean.push.z, 0.0f, -lean.push.x, 0.0f);
	if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(worldAxis)) < FLT_EPSILON) return;
	const DirectX::XMVECTOR worldUp = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

	for (const BendBone& bendBone : m_bones)
	{
		// a world axis turned by `degrees`, as a rotation in the bone's parent space (the space its offset rotates in)
		auto turn = [&](DirectX::XMVECTOR axisWorld, float degrees)
		{
			const DirectX::XMMATRIX toParent = DirectX::XMMatrixInverse(nullptr, skeleton.GetParentWorldTransform(bendBone.bone));
			const DirectX::XMVECTOR axis = DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(axisWorld, toParent));
			return DirectX::XMQuaternionRotationAxis(axis, DirectX::XMConvertToRadians(degrees * easedOut));
		};
		BendInput input;
		input.lean = &lean;
		input.kind = kind;
		input.degrees = lean.Blend(bendBone.degrees, kind);
		input.share = bendBone.share;
		input.worldAxis = worldAxis;
		input.worldUp = worldUp;
		input.turn = turn;
		BoneTransform offset{};
		offset.position = { 0.0f, 0.0f, 0.0f };
		offset.scale = { 1.0f, 1.0f, 1.0f };
		DirectX::XMStoreFloat4(&offset.rotation, bendBone.role(input));
		skeleton.SetBoneOffset(bendBone.bone, offset);
	}
}

void BoneBend::ClearBones(Skeleton& skeleton) const
{
	for (const BendBone& bendBone : m_bones) skeleton.RemoveBoneOffset(bendBone.bone);
}

void BoneBend::DrawTuningUI()
{
	// live: the next reaction uses them; the actor file stays as it is
	ImGui::SliderFloat("Flinch seconds", &m_flinchSeconds, kFlinchSecondsMin, kFlinchSecondsMax);
	for (BendBone& bendBone : m_bones)
	{
		if (!ImGui::TreeNode((bendBone.bone + " (" + bendBone.roleId + ")").c_str())) continue;
		ImGui::SliderFloat("Share", &bendBone.share, 0.0f, kShareMax);
		for (int from = 0; from < (int)HitReaction::From::Count; ++from)
		{
			const std::string label = std::string("Deg, hit from ") + HitReaction::FromName((HitReaction::From)from) + " (flinch / hurt / countered)";
			ImGui::SliderFloat3(label.c_str(), bendBone.degrees.values[from], 0.0f, kDegreesMax);
		}
		ImGui::TreePop();
	}
}
