#pragma once
#include <string>
#include <vector>

class IEventListener;

struct ListenerRegistry
{
	struct Entry
	{
		int token = 0;
		std::string eventId;
		IEventListener* listener = nullptr;
	};
	std::vector<Entry> entries; // subscribe order = call order
	int nextToken = 1;

	void Remove(int token)
	{
		for (auto entry = entries.begin(); entry != entries.end(); ++entry)
			if (entry->token == token) { entries.erase(entry); return; }
	}
	const Entry* Find(int token) const
	{
		for (const Entry& entry : entries) if (entry.token == token) return &entry;
		return nullptr;
	}
};
