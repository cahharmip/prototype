#pragma once
#include "BehaviorDocument.h"
#include "../Engine/Library/imgui/imgui.h"
#include <string>

class BehaviorTab
{
public:
	void Init(ActorWorkspace* workspace) { m_ws = workspace; }
	void Draw(ImVec2 origin, ImVec2 size);

	void SelectActor(const std::string& actorId);
	std::string GetSelectedActor() const { return m_ws->GetSelectedId(); }
	void SelectRow(int layer, int state);

private:
	struct Place
	{
		int layer = -1, state = -1, reaction = -1;
	};

	int GetCurrent() const;
	void FollowSelection();
	void Clamp(const OrderedJson& doc);
	void DrawTopBar(int actor, float width);
	void DrawProblems(const ActorDocument& d, const std::vector<std::string>& warnings);
	void DrawSheet(int actor, ImVec2 size);
	void DrawLayerHeader(int actor, int layer);
	void DrawStateRow(int actor, int layer, int state, float condWidth);
	void DrawEffectsStrip(const OrderedJson& doc);
	void DrawInspector(int actor, ImVec2 size);
	void DrawLayerInspector(int actor, int layer);
	void DrawStateInspector(int actor, int layer, int state);
	void DrawParams(int actor, int layer, int state);
	void DrawRows(int actor, Place place, const char* list, const char* addLabel);
	void DrawActions(int actor, Place place, const char* list, const char* addLabel);
	void DrawReactions(int actor, int layer, int state);
	void AddState(int actor, bool group);

	void EditState(int actor, int layer, int state, const std::function<void(OrderedJson&)>& change);
	static OrderedJson* Owner(OrderedJson& doc, const Place& place);

	ActorWorkspace* m_ws = nullptr;
	std::string m_viewOf;
	int m_layer = 0, m_state = -1;
	BehaviorFormat::Vocabulary m_words;
	bool m_scrollToSelection = false;
};
