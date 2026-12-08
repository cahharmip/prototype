#pragma once
#include "../Game/Timeline/TimelineFile.h"
#include "../Game/Actor/Body/ActorBody.h"
#include "../Engine/Library/imgui/imgui.h"
#include "../Engine/Library/nlohmann/json.hpp"
#include "ActorDocument.h"
#include "ModelPreview.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

class Renderer;

class TimelineTab
{
public:
	struct Entry
	{
		std::string name;
		std::string path;
		TimelineFile::Doc doc;
		TimelineFile::Doc disk;
		std::vector<std::string> diskProblems;
		std::string diskText;
		std::string text;
		std::vector<std::string> problems;
		std::vector<TimelineFile::Doc> undo;
		TimelineFile::Doc committed;
		bool Dirty() const { return text != diskText; }
		bool Editable() const { return diskProblems.empty() || Dirty(); }
	};
	enum class Drag { None, Move, Start, End, Scrub };

	TimelineTab() = default;
	TimelineTab(const TimelineTab&) = delete;
	TimelineTab& operator=(const TimelineTab&) = delete;

	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, ActorWorkspace* workspace);
	void SelectActor(const std::string& actorId);
	void Reload();
	void Tick(float seconds);
	void Draw(ImVec2 origin, ImVec2 size);

	void Select(const std::string& name);
	const Entry* GetSelected() const;
	int GetDirtyCount() const;
	std::string GetDirtyActors() const;
	const std::string& GetStatus() const { return m_status; }

	void SelectTrack(int index);
	void SelectClip(int index);
	void SetFrame(int frame);
	TimelineFile::Track* GetSelectedTrack();
	TimelineFile::Clip* GetSelectedClip();
	void BeginDrag(Drag mode, bool clip, int index, int frame);
	void DragTo(int frame);
	void EndDrag();
	void SetBarEnd(int frame);
	void SetLength(int frames);
	void AddTrack(TimelineFile::Type type);
	void DuplicateTrack(int index);
	void DeleteTrack(int index);
	void AddClip(const std::string& clip);
	void DeleteClip(int index);
	void DeleteSelected();
	void Undo();
	void Revert();
	bool Save();
	bool NewTimeline(const std::string& name, std::string& error);

private:
	struct Kept
	{
		std::vector<Entry> entries;
		int selected = 0;
	};

	void FollowSelection();
	void DropGoneActors();
	Entry* GetCurrent();
	void Refresh(Entry& e);
	void Commit();
	std::vector<std::string> ProblemsOf(const Entry& e) const;
	float SpeedAt(const Entry& e, int frame) const;
	int LaneFrames(const Entry& e) const;
	void HandleKeys();

	void DrawList(ImVec2 size);
	void DrawNewTimeline();
	void DrawBody(Entry& e, ImVec2 size);
	void DrawTransport(Entry& e);
	void DrawLanes(Entry& e);
	void DrawPreview(const Entry* e, ImVec2 pos, ImVec2 size);
	std::string GetNoTimelinesHint() const;
	void DrawInspector(Entry& e);
	void DrawTrackInspector(Entry& e, TimelineFile::Track& t);
	void DrawClipInspector(Entry& e, TimelineFile::Clip& c);
	void DrawProblems(const Entry& e);
	void ReadBody();

	ActorWorkspace* m_ws = nullptr;
	std::vector<Entry> m_entries;
	int m_selected = 0;
	std::map<std::string, Kept> m_kept;
	std::string m_actorId, m_actorFile;
	bool m_followed = false;
	std::filesystem::file_time_type m_actorSaveTime{};
	ActorBody::BodyDef m_body;
	TimelineFile::Offer m_offer;
	nlohmann::json m_actorJson;
	TimelineFile::Offer OfferFor(const std::string& name) const;
	std::vector<std::pair<std::string, std::string>> m_tuningTexts;

	int m_track = -1;
	int m_clip = -1;
	int m_frame = 0;
	bool m_playing = false;
	float m_frameAccum = 0.0f;
	char m_newName[64] = {};
	std::string m_newError;
	bool m_honourSpeed = true;
	int m_blendFrames = 10;

	Drag m_drag = Drag::None;
	bool m_dragClip = false;
	int m_dragIndex = -1;
	int m_dragGrab = 0;
	int m_dragStart0 = 0, m_dragEnd0 = 0, m_dragIn0 = 0;
	int m_laneFrames = 0;

	ModelPreview m_preview;
	std::string m_status;
};
