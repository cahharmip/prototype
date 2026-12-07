#include "GroundSlam.h"
#include "../Runtime/Signal.h"
#include "../../../Engine/Core/ParticleSystem.h"
#include "../../Data/DataProblems.h"
#include "../../Data/DataReader.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <sstream>

namespace
{
	void ReadBurst(const nlohmann::json& section, const char* key, GroundSlam::Burst& burst, DataProblems& problems)
	{
		if (!section.contains(key)) return;
		DataReader reader(section[key], std::string("groundSlam.") + key, problems);
		reader.Whole("count", burst.count, 0, 200);
		reader.Number("spread", burst.spread, 0.0f, 4.0f);
		reader.Number("speedMin", burst.speedMin, 0.0f, 50.0f);
		reader.Number("speedMax", burst.speedMax, 0.0f, 50.0f);
		reader.Number("lifeMin", burst.lifeMin, 0.0f, 5.0f);
		reader.Number("lifeMax", burst.lifeMax, 0.0f, 5.0f);
		reader.Number("length", burst.length, 0.0f, 10.0f);
	}

	SparkBurst SparkOf(const GroundSlam::Burst& burst, DirectX::XMFLOAT3 position, DirectX::XMFLOAT3 direction, DirectX::XMFLOAT4 color)
	{
		SparkBurst spark;
		spark.position = position;
		spark.direction = direction;
		spark.count = burst.count;
		spark.spread = burst.spread;
		spark.speedMin = burst.speedMin;
		spark.speedMax = burst.speedMax;
		spark.lifeMin = burst.lifeMin;
		spark.lifeMax = burst.lifeMax;
		spark.length = burst.length;
		spark.color = color;
		return spark;
	}
}

void GroundSlam::Read(const std::string& actorFile)
{
	m_on = false;
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("groundSlam")) return;
	DataProblems problems;
	{
		const nlohmann::json& section = root["groundSlam"];
		DataReader reader(section, "groundSlam", problems);
		reader.Text("box", m_tuning.box);
		reader.Text("signal", m_tuning.signal);
		reader.Color("color", m_tuning.color);
		reader.Number("feetLift", m_tuning.feetLift, 0.0f, 1.0f);
		reader.Whole("ringPoints", m_tuning.ringPoints, 0, 64);
		reader.Number("middleRise", m_tuning.middleRise, 0.0f, 5.0f);
		reader.Number("edgeOutward", m_tuning.edgeOutward, 0.0f, 5.0f);
		reader.MarkRead("middle");
		reader.MarkRead("edge");
		ReadBurst(section, "middle", m_tuning.middle, problems);
		ReadBurst(section, "edge", m_tuning.edge, problems);
	}
	problems.Log(actorFile + " (groundSlam)");
	m_on = true;
}

void GroundSlam::Land(DirectX::XMFLOAT3 center, float feetY, float radius, ParticleSystem* particles, SignalBoard* directorInbox,
	GameObject* source) const
{
	if (particles == nullptr) return;
	const float groundY = feetY + m_tuning.feetLift;
	if (directorInbox != nullptr)
	{
		Signal landed;
		landed.id = m_tuning.signal;
		landed.lifetime = SignalLifetime::Tick;
		landed.clock = DurationClock::World;
		landed.payload = { source, nullptr, { center.x, groundY, center.z }, 0.0f };
		directorInbox->Post(landed);
	}

	particles->Emit(SparkOf(m_tuning.middle, { center.x, groundY, center.z }, { 0.0f, m_tuning.middleRise, 0.0f }, m_tuning.color));
	for (int point = 0; point < m_tuning.ringPoints; ++point)
	{
		const float angle = DirectX::XM_2PI * point / m_tuning.ringPoints;
		const float outX = cosf(angle);
		const float outZ = sinf(angle);
		particles->Emit(SparkOf(m_tuning.edge, { center.x + outX * radius, groundY, center.z + outZ * radius },
			{ outX * m_tuning.edgeOutward, 1.0f, outZ * m_tuning.edgeOutward }, m_tuning.color));
	}
}
