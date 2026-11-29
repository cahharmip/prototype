#pragma once
#include "BehaviorDocument.h"
#include "../Engine/Library/imgui/imgui.h"
#include <string>

// The Behavior Editor tab (the Director's mockup, D-52 / D-53): actor -> behavior -> "reads input", then a sheet like
// a spreadsheet (layer -> group -> state, its conditions as chips, its Task) and an inspector for the selected row.
// Panels only draw and ask; every change goes through ActorWorkspace::Edit (one undo step, the game's verdict).
class BehaviorTab
{
public:
	void Init(ActorWorkspace* workspace) { m_ws = workspace; }
	void Draw(ImVec2 origin, ImVec2 size);

	// picks the editor's one selected actor (ActorWorkspace::Select): every tab shows it ("" = the first actor)
	void SelectActor(const std::string& actorId);
	std::string SelectedActor() const { return m_ws->SelectedId(); }
	void SelectRow(int layer, int state);          // state -1 = the layer itself

private:
	// where a row list or an action list lives: a state, or one of its reactions
	struct Place
	{
		int layer = -1, state = -1, reaction = -1;
	};

	int Current() const; // the selected actor in the workspace, -1 = none
	void FollowSelection(); // another actor picked (here or in another tab): the sheet starts at its top row
	void Clamp(const OrderedJson& doc);
	void DrawTopBar(int actor, float width);
	void DrawVerdict(const ActorDocument& d, const std::vector<std::string>& warnings);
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
	static OrderedJson* Owner(OrderedJson& doc, const Place& place); // the state / reaction object, or null

	ActorWorkspace* m_ws = nullptr;
	std::string m_viewOf; // the actor the sheet's selection below belongs to
	int m_layer = 0, m_state = -1; // the sheet's selection (state -1 = the layer row)
	BehaviorFormat::Vocabulary m_words;
	bool m_scrollToSelection = false;
};
