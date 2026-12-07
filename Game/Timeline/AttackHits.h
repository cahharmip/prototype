#pragma once
#include "../../Engine/Component/Timeline.h"
#include "TimelineFile.h"
#include <string>
#include <vector>

namespace AttackHits
{
	struct Hit
	{
		std::string id;
		int colliderStart = 0;
		int colliderEnd = 0;
	};
	struct Attack
	{
		std::string timeline;
		Timeline* target = nullptr;
		std::vector<Hit> hits;
		bool refused = false;
	};

	std::vector<Hit> HitsOf(const TimelineFile::Doc& doc);
}
