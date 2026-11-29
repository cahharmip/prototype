// BadassEditor.exe (D-50): the engine's own main loop (Engine/Platform/Main.cpp, wWinMain in dx11-engine.lib) runs
// this IGame instead of the fight. It links GameCore.lib, so the actor files are checked by the game's own loader,
// Task registry and Status resolver: "the editor says OK" means "the game loads it".
// Run it from the repo root (asset + shader paths are relative), like the game.
#include "../Engine/Core/IGame.h"
#include "../Engine/Core/InputManager.h"
#include "../Engine/Core/Renderer.h"
#include "../Engine/Core/IScene.h" // SceneManager holds unique_ptr<IScene>: the full type is needed
#include "../Engine/Core/SceneManager.h"
#include "../Engine/Library/imgui/imgui.h"
#include "../Game/Actor/Runtime/Motion.h"
#include "../Game/Actor/Runtime/Task.h"
#include "../Game/Timeline/ActorTimelines.h"
#include "../Game/Scene/StatusResolver.h"
#include "ActorDocument.h"
#include "ActorTab.h"
#include "BehaviorTab.h"
#include "EditorStyle.h"
#include "ModelPreview.h"
#include "TimelineTab.h"
#include <string>

namespace
{
	const char* kActorsFolder = "Game/Assets/Actors/";     // the game's folder (DemoScene::kActorsFolder)
	const char* kStatusPath = "Game/Assets/Tuning/status.json"; // its verdict events are what actor rows may wait for
	const char* kEditorLookFolder = "Editor/Assets/";      // the viewport's look profile
	constexpr int kWindowWidth = 1600, kWindowHeight = 900; // client size: the three Actor panels side by side
	constexpr float kTopBarHeight = 52.0f;
	constexpr float kFooterHeight = 30.0f;

	enum Tab { kActor, kAnimation, kTimeline, kBehavior, kScenario, kPlayground, kTabCount };
	const char* kTabNames[kTabCount] = { "Actor Editor", "Animation Editor", "Timeline Editor", "Behavior Editor", "Scenario Editor", "Playground (For Test)" };
	// what an unbuilt tab says it will do (D-50 lists the tabs; S7 builds Scenario + Playground)
	const char* kTabTodo[kTabCount] = {
		"",
		"Animation Editor: preview clips, bend and trim them, mark events on the clip.",
		"",
		"",
		"Scenario Editor: what the Director tells the camera, time and effects when something happens.",
		"Playground: run an actor in a test arena with fake input and watch its rules decide.",
	};
}

class EditorGame : public IGame
{
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override
	{
		m_width = (float)width;
		m_height = (float)height;
		// the engine's loop forwards window resizes to the SceneManager: it must exist, even with no scene in it
		SceneManager::Init(device, context, renderer, width, height);
		renderer->SetLookFolder(kEditorLookFolder);
		// the same start-up the fight does before it loads actors (DemoScene::Init)
		TaskRegistry::RegisterGameTasks();
		MotionRegistry::RegisterGameMotions(); // the Timeline tab offers the motions the game runs
		m_status.Load(kStatusPath);
		ActorLoadContext actorContext;
		actorContext.externalEvents = m_status.VerdictEventIds();
		m_workspace.Configure(actorContext);
		m_preview.Init(device, context, renderer);
		m_workspace.LoadFolder(kActorsFolder);
		m_actorTab.Init(&m_workspace, &m_preview);
		m_behaviorTab.Init(&m_workspace);
		// the first actor (file order) with a timeline folder: no C++ name picks it (one selection for every tab comes later)
		std::string timelineActor, timelineFile;
		for (int i = 0; i < m_workspace.Count() && timelineActor.empty(); ++i)
			if (const ActorDocument& d = m_workspace.At(i); !d.refused && !ActorTimelines::NamesOf(d.Id()).empty()) { timelineActor = d.Id(); timelineFile = d.path; }
		m_timelineTab.Init(device, context, renderer, timelineActor, timelineFile);
		m_message = "Loaded " + std::to_string(m_workspace.Count()) + " actor" + (m_workspace.Count() == 1 ? "" : "s") + " from " + kActorsFolder;
	}

	void OnImGuiReady() override
	{
		EditorStyle::Apply();
		HWND window = (HWND)ImGui::GetMainViewport()->PlatformHandleRaw;
		if (window == nullptr) return;
		SetWindowTextW(window, L"Badass Editor");
		// a bigger client area than the game's 1280x720: list + parts + viewport need the width
		RECT r{ 0, 0, kWindowWidth, kWindowHeight };
		AdjustWindowRect(&r, (DWORD)GetWindowLongW(window, GWL_STYLE), FALSE);
		SetWindowPos(window, nullptr, 40, 40, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
	}

	void Update(uint64_t deltaTime) override
	{
		m_preview.Tick(deltaTime / 1000000.0f); // the fixed 60 Hz tick: the clip plays at game speed
		if (m_tab == kTimeline) m_timelineTab.Tick(deltaTime / 1000000.0f);
	}

	void Draw(uint64_t) override
	{
		const ImVec2 display = ImGui::GetIO().DisplaySize;
		m_width = display.x;
		m_height = display.y;
		Shortcuts();
		DrawTopBar();
		const ImVec2 bodyPos(0, kTopBarHeight), bodySize(m_width, m_height - kTopBarHeight - kFooterHeight);
		if (m_tab == kActor)
		{
			switch (m_actorTab.Draw(bodyPos, bodySize))
			{
			case ActorTab::Goto::Timeline: Open(kTimeline); break;
			case ActorTab::Goto::Behavior: m_behaviorTab.SelectActor(m_actorTab.SelectedId()); Open(kBehavior); break;
			default: break;
			}
		}
		else if (m_tab == kBehavior) m_behaviorTab.Draw(bodyPos, bodySize);
		else if (m_tab == kTimeline) m_timelineTab.Draw(bodyPos, bodySize);
		else DrawTodoTab(bodyPos, bodySize);
		DrawFooter();
		DrawDialogs();
	}

	void Dispose() override {}

	void Open(int tab) { m_requestTab = tab; } // selected on the next frame (ImGui's tab bar takes it there)

private:
	void Shortcuts()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (io.WantTextInput) return; // Ctrl+Z inside a text field undoes the typing, not the document
		if (!ActorFileActions()) return;
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) Undo();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) Save();
	}

	// Undo / Reload / Save act on the actor files; the Timeline tab has its own (on its attack files), so there these
	// would look like they act on what is on screen
	bool ActorFileActions() const { return m_tab != kTimeline; }

	void Save()
	{
		std::string message;
		if (m_workspace.SaveAll(message)) m_message = message;
		else { m_refusal = message; m_showRefusal = true; m_message = "Not saved: the game would refuse it (see the list)"; }
	}

	void Undo()
	{
		if (!m_workspace.CanUndo()) return;
		const std::string keep = m_actorTab.SelectedId();
		m_workspace.Undo();
		m_actorTab.Select(m_workspace.Find(keep) >= 0 ? keep : "");
		m_message = "Undone";
	}

	void Reload()
	{
		const std::string keep = m_actorTab.SelectedId();
		m_workspace.LoadFolder(kActorsFolder);
		m_actorTab.RescanAssets();
		m_actorTab.Select(m_workspace.Find(keep) >= 0 ? keep : "");
		m_message = "Reloaded " + std::to_string(m_workspace.Count()) + " actors from disk";
	}

	void DrawTopBar()
	{
		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(ImVec2(m_width, kTopBarHeight));
		ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 10));
		ImGui::Begin("##topbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14, 7));
		if (ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_FittingPolicyScroll))
		{
			for (int t = 0; t < kTabCount; ++t)
			{
				const ImGuiTabItemFlags flags = m_requestTab == t ? ImGuiTabItemFlags_SetSelected : 0;
				if (ImGui::BeginTabItem(kTabNames[t], nullptr, flags)) { m_tab = t; ImGui::EndTabItem(); }
			}
			m_requestTab = -1;
			ImGui::EndTabBar();
		}
		ImGui::PopStyleVar();

		if (ActorFileActions()) DrawFileActions();
		ImGui::End();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	// Undo / Reload / Save, right-aligned in the top bar
	void DrawFileActions()
	{
		const float buttons = 3 * 86.0f + 2 * ImGui::GetStyle().ItemSpacing.x;
		ImGui::SameLine(m_width - buttons - 16);
		ImGui::SetCursorPosY(10);
		ImGui::BeginDisabled(!m_workspace.CanUndo());
		if (ImGui::Button("Undo", ImVec2(86, 0))) Undo();
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Reload", ImVec2(86, 0)))
		{
			if (m_workspace.AnyDirty()) m_confirmReload = true;
			else Reload();
		}
		ImGui::SameLine();
		if (EditorStyle::AccentButton("Save", ImVec2(86, 0))) Save();
	}

	void DrawTodoTab(ImVec2 pos, ImVec2 size)
	{
		ImGui::SetNextWindowPos(pos);
		ImGui::SetNextWindowSize(size);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
		ImGui::Begin("##todo", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
		const ImVec2 card(560, 190);
		ImGui::SetCursorPos(ImVec2((size.x - card.x) * 0.5f, (size.y - card.y) * 0.4f));
		EditorStyle::BeginCard("##todo_card", card.y, card.x);
		ImGui::PushFont(EditorStyle::GetFonts().title);
		ImGui::TextUnformatted(kTabNames[m_tab]);
		ImGui::PopFont();
		ImGui::TextColored(EditorStyle::kWarn, "TODO: coming later");
		ImGui::Dummy(ImVec2(0, 4));
		EditorStyle::Hint(kTabTodo[m_tab]);
		ImGui::Dummy(ImVec2(0, 8));
		if (EditorStyle::QuietButton("Back to the Actor Editor")) Open(kActor);
		EditorStyle::EndCard();
		ImGui::End();
		ImGui::PopStyleColor();
	}

	void DrawFooter()
	{
		ImGui::SetNextWindowPos(ImVec2(0, m_height - kFooterHeight));
		ImGui::SetNextWindowSize(ImVec2(m_width, kFooterHeight));
		ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 5));
		ImGui::Begin("##footer", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
		const bool timeline = m_tab == kTimeline; // the footer speaks of the files the tab on screen edits
		const int dirty = timeline ? m_timelineTab.DirtyCount() : m_workspace.DirtyCount();
		const ImVec2 p = ImGui::GetCursorScreenPos();
		ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + 5, p.y + ImGui::GetTextLineHeight() * 0.5f + 1), 4.0f,
			ImGui::GetColorU32(dirty ? EditorStyle::kWarn : EditorStyle::kGood));
		ImGui::Dummy(ImVec2(12, 0));
		ImGui::SameLine();
		if (dirty == 0) ImGui::TextUnformatted("No unsaved changes");
		else ImGui::Text("Unsaved changes (%d %s%s)", dirty, timeline ? "attack timeline" : "actor", dirty == 1 ? "" : "s");
		ImGui::SameLine(0, 30);
		ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
		ImGui::TextUnformatted(timeline ? m_timelineTab.Status().c_str() : m_message.c_str());
		ImGui::PopStyleColor();
		ImGui::End();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	void DrawDialogs()
	{
		if (m_showRefusal) { ImGui::OpenPopup("Not saved"); m_showRefusal = false; }
		ImGui::SetNextWindowSize(ImVec2(720, 0), ImGuiCond_Appearing);
		if (ImGui::BeginPopupModal("Not saved", nullptr, ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::BeginChild("##refusal", ImVec2(0, 320), ImGuiChildFlags_Border);
			ImGui::TextWrapped("%s", m_refusal.c_str());
			ImGui::EndChild();
			if (EditorStyle::AccentButton("OK", ImVec2(110, 0))) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (m_confirmReload) { ImGui::OpenPopup("Reload from disk?"); m_confirmReload = false; }
		ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_Appearing);
		if (ImGui::BeginPopupModal("Reload from disk?", nullptr, ImGuiWindowFlags_NoSavedSettings))
		{
			EditorStyle::Hint("The unsaved changes are dropped and cannot be undone.");
			if (EditorStyle::AccentButton("Reload", ImVec2(110, 0))) { Reload(); ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel", ImVec2(110, 0))) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
	}

	float m_width = 0, m_height = 0;
	int m_tab = kActor;
	int m_requestTab = -1;
	StatusResolver m_status;
	ActorWorkspace m_workspace;
	ModelPreview m_preview;
	ActorTab m_actorTab;
	BehaviorTab m_behaviorTab;
	TimelineTab m_timelineTab;
	std::string m_message;
	std::string m_refusal;
	bool m_showRefusal = false;
	bool m_confirmReload = false;
};

IGame* CreateGame() { return new EditorGame(); }
