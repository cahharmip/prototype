#include "AttackHits.h"

std::vector<AttackHits::Hit> AttackHits::HitsOf(const TimelineFile::Doc& doc)
{
	std::vector<Hit> hits;
	for (const TimelineFile::Track& t : doc.tracks)
		if (t.kind == TimelineFile::Kind::Hitbox) hits.push_back({ t.id, t.start, t.end });
	return hits;
}
