#include "TargetMoves.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <cfloat>
#include <cmath>
#include <fstream>
#include <sstream>

TargetMoves::Tracking TargetMoves::ReadTracking(const std::string& actorFile)
{
	Tracking tracking;
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("tracking")) return tracking;
	DataProblems problems;
	{
		DataReader section(root["tracking"], "tracking", problems);
		section.Number("degreesPerFrame", tracking.degreesPerFrame, 0.0f, 45.0f);
		section.Number("windUpYawOffset", tracking.windUpYawOffset, -90.0f, 90.0f);
	}
	problems.Log(actorFile + " (tracking)");
	return tracking;
}

void TargetMoves::MoveForward(GameObject& body, float distance)
{
	DirectX::XMFLOAT3 pos = body.transform->GetPosition();
	float yawRad = DirectX::XMConvertToRadians(body.transform->GetRotation().y);
	pos.x += sinf(yawRad) * distance;
	pos.z += cosf(yawRad) * distance;
	StageMover::Move(&body, pos);
}

void TargetMoves::Orbit(GameObject& body, const GameObject& target, float arcLength)
{
	DirectX::XMFLOAT3 pos = body.transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	float dx = pos.x - targetPos.x; // target -> body
	float dz = pos.z - targetPos.z;
	float radius = sqrtf(dx * dx + dz * dz);
	if (radius < FLT_EPSILON) return;

	// facing the target, the body's right is (dz, -dx) / radius, so a + angle turns target -> body that way
	float angle = arcLength / radius;
	float cosine = cosf(angle);
	float sine = sinf(angle);
	pos.x = targetPos.x + dx * cosine + dz * sine;
	pos.z = targetPos.z - dx * sine + dz * cosine;
	StageMover::Move(&body, pos);
}

void TargetMoves::TurnToward(GameObject& body, const GameObject& target, float maxDegrees, float yawOffset)
{
	DirectX::XMFLOAT3 pos = body.transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	DirectX::XMFLOAT3 rot = body.transform->GetRotation();

	float targetYaw = DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z));
	targetYaw += yawOffset;

	// the shortest way round: the difference wrapped into [-180, 180]
	float diff = fmodf(targetYaw - rot.y + 540.0f, 360.0f) - 180.0f;
	if (diff > maxDegrees) diff = maxDegrees;
	if (diff < -maxDegrees) diff = -maxDegrees;

	rot.y += diff;
	rot.y = fmodf(rot.y, 360.0f);
	body.transform->SetRotation(rot);
}

float TargetMoves::Distance(const GameObject& body, const GameObject& target)
{
	DirectX::XMFLOAT3 pos = body.transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;

	return sqrtf(dx * dx + dz * dz);
}
