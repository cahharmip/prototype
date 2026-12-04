#pragma once
#include "TaskTuning.h"
#include "../../GameObject/Enemy.h"

// What the enemy's Tasks share while its body is still the C++ Enemy: the enemy they drive, and a state timeline
// named in the state's tuning (one of the timelines its states play, checked when the file loads).
class EnemyTask : public Task
{
public:
	void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
	{
		m_enemy = dynamic_cast<Enemy*>(actor.body);
		if (m_enemy == nullptr) problems.push_back("its body is not the C++ Enemy, the only body this Task drives");
	}

protected:
	static void ReadTimeline(const nlohmann::json& tuning, const char* key, std::string& out, std::vector<std::string>& problems)
	{
		if (TaskTuning::Text(tuning, key, out, problems) && !Enemy::IsStateTimeline(out))
			problems.push_back(std::string("tuning \"") + key + "\": \"" + out + "\" is not one of the enemy's state timelines");
	}

	Enemy* m_enemy = nullptr;
};
