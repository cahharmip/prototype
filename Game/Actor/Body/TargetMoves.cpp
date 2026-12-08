#include "TargetMoves.h"
#include "BodyMotor.h"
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

void TargetMoves::MoveForward(BodyMotor& body, float distance)
{
	DirectX::XMFLOAT3 pos = body.GetPosition();
	float yawRad = DirectX::XMConvertToRadians(body.GetYaw());
	pos.x += sinf(yawRad) * distance;
	pos.z += cosf(yawRad) * distance;
	body.MoveTo(pos);
}

void TargetMoves::Orbit(BodyMotor& body, const GameObject& target, float arcLength)
{
	DirectX::XMFLOAT3 pos = body.GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	float dx = pos.x - targetPos.x;
	float dz = pos.z - targetPos.z;
	float radius = sqrtf(dx * dx + dz * dz);
	if (radius < FLT_EPSILON) return;

	float angle = arcLength / radius;
	float cosine = cosf(angle);
	float sine = sinf(angle);
	pos.x = targetPos.x + dx * cosine + dz * sine;
	pos.z = targetPos.z - dx * sine + dz * cosine;
	body.MoveTo(pos);
}

void TargetMoves::TurnToward(BodyMotor& body, const GameObject& target, float maxDegrees, float yawOffset)
{
	DirectX::XMFLOAT3 pos = body.GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	DirectX::XMFLOAT3 rot{ 0.0f, body.GetYaw(), 0.0f };

	float targetYaw = DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z));
	targetYaw += yawOffset;

	float diff = fmodf(targetYaw - rot.y + 540.0f, 360.0f) - 180.0f;
	if (diff > maxDegrees) diff = maxDegrees;
	if (diff < -maxDegrees) diff = -maxDegrees;

	rot.y += diff;
	rot.y = fmodf(rot.y, 360.0f);
	body.TurnTo(rot.y);
}

float TargetMoves::Distance(const BodyMotor& body, const GameObject& target)
{
	DirectX::XMFLOAT3 pos = body.GetPosition();
	DirectX::XMFLOAT3 targetPos = target.transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;

	return sqrtf(dx * dx + dz * dz);
}
