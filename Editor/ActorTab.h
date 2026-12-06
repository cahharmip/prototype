#pragma once
#include "ActorDocument.h"
#include "../Engine/Library/imgui/imgui.h"
#include <functional>
#include <string>
#include <vector>

class ModelPreview;

// The Actor Editor tab (the Director's mockup + D-55 Colliders): actor list | the actor's parts | 3D viewport.
// Panels only draw and ask; every change goes through ActorWorkspace::Edit (one undo step each).
class ActorTab
{
public:
	enum class Goto { None, Timeline, Behavior }; // a button that opens another tab
	enum class Section { Top, Model, Behaviors, Stats, Effects, Colliders, Settings };

	void Init(ActorWorkspace* workspace, ModelPreview* preview);
	void RescanAssets(); // the .model / .mat.json / .anim lists (on start and on Reload)

	// draws the tab in the given rectangle (window pixels) and the 3D viewport into its right part
	Goto Draw(ImVec2 origin, ImVec2 size);

	// picks the editor's one selected actor (ActorWorkspace::Select): every tab shows it ("" = none)
	void Select(const std::string& actorId);
	std::string SelectedId() const { return m_ws->SelectedId(); }
	void ScrollTo(Section section) { m_scrollTo = section; }
	// opens the entry window of a list ("stats", "effects", and the body's "clips", "colliders")
	void OpenEntry(const std::string& list, int index);

private:
	struct Field;
	struct ListSpec;
	struct EntryWindow
	{
		bool open = false, justOpened = false;
		std::string list;        // the list's key in the file
		int index = -1;          // -1 = a new entry
		OrderedJson entry;
		std::string error;
	};

	int Current() const; // the selected actor's index in the workspace, -1 = none
	void FollowSelection(); // another actor picked (here or in another tab): its view starts fresh
	void DrawActorList(ImVec2 size);
	void DrawParts(int actor, ImVec2 size, Goto& go);
	void DrawRefused(const ActorDocument& d);
	void DrawProblems(const ActorDocument& d);
	void DrawModel(int actor);
	void DrawViewportClips(int actor);                       // the viewport bar's animation box, + Add, Import FBX, Edit
	void ImportFbx(int actor); // pick an FBX, convert it (Tools/AssetConverter), add it to the clips, play it
	int ClipIndex(int actor, const std::string& id) const;  // -1 = no clip with that id
	void DrawBehaviors(int actor, Goto& go);
	void DrawStats(int actor);
	void DrawEffects(int actor);
	void DrawColliders(int actor);
	void DrawSettings(int actor); // the body's settings sections (neck twist, tracking, controller, holds, slam, phases)
	void DrawEntryWindow(int actor);
	void DrawModifiers(int actor, OrderedJson& entry);
	void DrawAddActor();
	void DrawTodoModel();
	void UpdatePreview(int actor);
	bool SectionStart(Section s, const char* title);
	void ScrollMark(Section s);
	bool PickFromList(const char* id, const OrderedJson* list, int& selected, const char* empty); // a combo over entries' names

	static const ListSpec& Spec(const std::string& list);
	static const OrderedJson* Entries(const OrderedJson& doc, const ListSpec& spec); // the list, top level or in the body
	// one undo step that changes the body section / one list (the body is made at its canonical place if missing)
	void EditBody(int actor, const std::function<void(OrderedJson& body)>& change);
	void EditList(int actor, const ListSpec& spec, const std::function<void(OrderedJson& list)>& change);

	ActorWorkspace* m_ws = nullptr;
	ModelPreview* m_preview = nullptr;
	std::string m_viewOf; // the actor the view state below belongs to
	int m_renaming = -1;            // actor row being renamed (double-click), -1 = none
	char m_renameBuffer[128] = {};
	bool m_renameFocus = false;
	bool m_addActorOpen = false;
	char m_addActorName[128] = {};
	bool m_todoModelOpen = false;
	Section m_scrollTo = Section::Top;
	bool m_scrollPending = false;
	bool m_scrollTop = false;

	// per actor view state (not saved): the clip playing, the selected rows
	static constexpr int kNoClip = -2; // the viewport holds the model still (picked, not the -1 "not chosen yet")
	int m_clip = -1, m_layer = 0, m_statRow = -1, m_effectRow = -1, m_colliderRow = -1;
	double m_scaleEdit = 1.0, m_yawEdit = 0.0;
	bool m_scaleEditing = false, m_yawEditing = false;
	EntryWindow m_entry;

	std::vector<std::string> m_models, m_materials, m_clips; // asset files (repo-relative, '/')
	std::vector<std::string> m_bones;                       // the selected model's bones
	std::string m_bonesOf;
	std::string m_importMessage; // the last FBX import: what was added, or why it failed
	bool m_importInPlace = true;  // imports drop the clip's root motion (the game moves the body itself)
};
