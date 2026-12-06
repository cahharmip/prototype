#pragma once
#include "TaskTuning.h"
#include "../Body/ActorBody.h"
#include <utility>

// What the enemy's Tasks share: the body they drive (an actor body with a controller, its actor file's "controller"),
// and the state timelines named in the state's tuning (one of the timelines its file's "timelines" says its states
// play, checked when the body is bound).
class EnemyTask : public Task
{
public:
	void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
	{
		m_enemy = dynamic_cast<ActorBody*>(actor.body);
		if (m_enemy == nullptr || !m_enemy->HasController())
		{
			problems.push_back("its body has no \"controller\" (its AI), the only kind of body this Task drives");
			m_enemy = nullptr;
			return;
		}
		for (const auto& [key, name] : m_namedTimelines)
			if (!m_enemy->IsStateTimeline(name))
				problems.push_back(std::string("tuning \"") + key + "\": \"" + name + "\" is not one of its file's \"timelines\".states");
	}

protected:
	void ReadTimeline(const nlohmann::json& tuning, const char* key, std::string& out, std::vector<std::string>& problems)
	{
		if (TaskTuning::Text(tuning, key, out, problems)) m_namedTimelines.push_back({ key, out });
	}

	ActorBody* m_enemy = nullptr;

private:
	std::vector<std::pair<std::string, std::string>> m_namedTimelines; // tuning key, timeline name
};
