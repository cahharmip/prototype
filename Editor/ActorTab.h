#pragma once
#include "ActorDocument.h"
#include "../Engine/Library/imgui/imgui.h"
#include <functional>
#include <string>
#include <vector>

class ModelPreview;

class ActorTab
{
public:
	enum class Goto { None, Timeline, Behavior };
	enum class Section { Top, Model, Behaviors, Stats, Effects, Colliders, Settings };

	void Init(ActorWorkspace* workspace, ModelPreview* preview);
	void RescanAssets();

	Goto Draw(ImVec2 origin, ImVec2 size);

	void Select(const std::string& actorId);
	std::string GetSelectedId() const { return m_ws->GetSelectedId(); }
	void ScrollTo(Section section) { m_scrollTo = section; }
	void OpenEntry(const std::string& list, int index);

private:
	struct Field;
	struct ListSpec;
	struct EntryWindow
	{
		bool open = false, justOpened = false;
		std::string list;
		int index = -1;
		OrderedJson entry;
		std::string error;
	};

	int GetCurrent() const;
	void FollowSelection();
	void DrawActorList(ImVec2 size);
	void DrawParts(int actor, ImVec2 size, Goto& go);
	void DrawRefused(const ActorDocument& d);
	void DrawProblems(const ActorDocument& d);
	void DrawModel(int actor);
	void DrawViewportClips(int actor);
	void ImportFbx(int actor);
	int ClipIndex(int actor, const std::string& id) const;
	void DrawBehaviors(int actor, Goto& go);
	void DrawStats(int actor);
	void DrawEffects(int actor);
	void DrawColliders(int actor);
	void DrawSettings(int actor);
	void DrawEntryWindow(int actor);
	void DrawModifiers(int actor, OrderedJson& entry);
	void DrawAddActor();
	void DrawTodoModel();
	void UpdatePreview(int actor);
	bool SectionStart(Section s, const char* title);
	void ScrollMark(Section s);
	bool PickFromList(const char* id, const OrderedJson* list, int& selected, const char* empty);

	static const ListSpec& Spec(const std::string& list);
	static const OrderedJson* Entries(const OrderedJson& doc, const ListSpec& spec);
	void EditBody(int actor, const std::function<void(OrderedJson& body)>& change);
	void EditList(int actor, const ListSpec& spec, const std::function<void(OrderedJson& list)>& change);

	ActorWorkspace* m_ws = nullptr;
	ModelPreview* m_preview = nullptr;
	std::string m_viewOf;
	int m_renaming = -1;
	char m_renameBuffer[128] = {};
	bool m_renameFocus = false;
	bool m_addActorOpen = false;
	char m_addActorName[128] = {};
	bool m_todoModelOpen = false;
	Section m_scrollTo = Section::Top;
	bool m_scrollPending = false;
	bool m_scrollTop = false;

	static constexpr int kNoClip = -2;
	int m_clip = -1, m_layer = 0, m_statRow = -1, m_effectRow = -1, m_colliderRow = -1;
	double m_scaleEdit = 1.0, m_yawEdit = 0.0;
	bool m_scaleEditing = false, m_yawEditing = false;
	EntryWindow m_entry;

	std::vector<std::string> m_models, m_materials, m_clips;
	std::vector<std::string> m_bones;
	std::string m_bonesOf;
	std::string m_importMessage;
	bool m_importInPlace = true;
};
