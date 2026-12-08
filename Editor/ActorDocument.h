#pragma once
#include "../Engine/Library/nlohmann/json.hpp"
#include "../Game/Actor/Runtime/ActorFile.h"
#include <functional>
#include <string>
#include <vector>

using OrderedJson = nlohmann::ordered_json;

namespace ActorFormat
{
	const std::vector<std::string>& GetTopLevelOrder();
	const std::vector<std::string>& EntryOrder(const std::string& list);

	void UpgradeKeys(OrderedJson& doc);

	void Set(OrderedJson& object, const std::string& key, OrderedJson value, const std::vector<std::string>& order);

	std::string Write(const OrderedJson& doc);
}

struct ActorDocument
{
	std::string path;
	std::string diskText;
	std::string savedText;
	OrderedJson doc;
	bool refused = false;
	std::vector<std::string> problems;
	bool dirty = false;

	bool OnDisk() const { return !diskText.empty(); }
	std::string GetId() const;
	std::string GetName() const;
};

class ActorWorkspace
{
public:
	void Configure(ActorLoadContext context) { m_context = std::move(context); }
	const ActorLoadContext& GetContext() const { return m_context; }

	void LoadFolder(const std::string& folder);
	const std::string& GetFolder() const { return m_folder; }

	int GetCount() const { return (int)m_docs.size(); }
	const ActorDocument& At(int i) const { return m_docs[i]; }
	int Find(const std::string& id) const;

	void Select(const std::string& actorId) { m_selectedId = actorId; KeepSelection(); }
	int GetSelected() const { return Find(m_selectedId); }
	std::string GetSelectedId() const { return GetSelected() >= 0 ? At(GetSelected()).GetId() : std::string(); }

	void Edit(int actor, const std::function<void(OrderedJson&)>& change);
	bool CanUndo() const { return !m_undo.empty(); }
	void Undo();
	int AddActor(const std::string& displayName);

	bool AnyDirty() const;
	int GetDirtyCount() const;
	bool SaveAll(std::string& message);

	std::vector<std::string> Validate(const OrderedJson& doc, const std::string& label) const;

	static std::string MakeId(const std::string& name, const std::vector<std::string>& taken);

private:
	void Refresh(ActorDocument& d) const;
	void KeepSelection();
	bool LoadOne(const std::string& path, ActorDocument& out) const;

	std::string m_folder;
	std::string m_selectedId;
	std::vector<ActorDocument> m_docs;
	std::vector<std::vector<ActorDocument>> m_undo;
	ActorLoadContext m_context;
};
