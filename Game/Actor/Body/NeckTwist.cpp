#include "NeckTwist.h"
#include "../../../Engine/Component/Skeleton.h"
#include "../../../Engine/pch.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <cmath>
#include <fstream>
#include <sstream>

void NeckTwist::Read(const std::string& actorFile)
{
	m_on = false;
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("neckTwist")) return;
	DataProblems problems;
	{
		DataReader section(root["neckTwist"], "neckTwist", problems);
		section.Text("bone", m_tuning.bone);
		section.Color3("axis", m_tuning.axis, -1.0f, 1.0f); // [x, y, z]
		section.Number("share", m_tuning.share, -1.5f, 1.5f);
		section.Number("returnDegreesPerSecond", m_tuning.returnDegreesPerSecond, 0.0f, 3600.0f);
	}
	problems.Log(actorFile + " (neckTwist)");
	m_on = true;
}

void NeckTwist::Update(Skeleton& skeleton, float deltaTime)
{
	if (!m_on) return;
	if (!m_trackedThisFrame && m_degrees != 0.0f)
	{
		float back = m_tuning.returnDegreesPerSecond * deltaTime;
		if (fabsf(m_degrees) <= back) m_degrees = 0.0f;
		else m_degrees -= (m_degrees > 0.0f ? back : -back);
	}
	m_trackedThisFrame = false;

	if (m_degrees == 0.0f)
	{
		// a hurt / countered bend may still be running on other bones: drop only the neck's offset
		if (m_applied) { skeleton.RemoveBoneOffset(m_tuning.bone); m_applied = false; }
		return;
	}

	DirectX::XMVECTOR quat = DirectX::XMQuaternionRotationAxis(DirectX::XMLoadFloat3(&m_tuning.axis), DirectX::XMConvertToRadians(m_degrees));
	BoneTransform offset{};
	offset.position = { 0.0f, 0.0f, 0.0f };
	offset.scale = { 1.0f, 1.0f, 1.0f };
	DirectX::XMStoreFloat4(&offset.rotation, quat);
	skeleton.SetBoneOffset(m_tuning.bone, offset); // applied after the clip's rotation, round an axis in the parent's space
	m_applied = true;
}
