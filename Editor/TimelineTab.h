#pragma once
#include "../Game/Timeline/EnemyAttackSlowdown.h"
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

// The Timeline Editor tab: the selected actor's timelines (Game/Assets/Timelines/<actor id>/*.timeline) as lanes on a frame
// ruler, edited in place: drag a bar's middle to move it, its edges to set its start / end (a clip's left edge trims
// its first frame); the selected bar's numbers in the panel on the right; add / delete bars. The model preview plays
// the attack's clips with the engine's own AnimationTimelineTrack at the frame under the playhead, the attack boxes on
// at that frame, and a tracking bar's reach as a ring with a stand-in target. The slow wind-ups the game adds at load
// are drawn from the game's own placement rule. Save writes the file only when the game's own checks pass: the file
// check against the names the actor offers (its attack colliders and clips, from its actor file), the registered
// motions its body can run and the params of the states that play the file (ActorTimelines::OfferOf / ParamsFor,
// as the game binds them), and the tuning files that cover this actor: enemy_attacks.json's hit list ("actor" names
// whose timelines it covers) and every tuning file that names one of its hits; anything else is listed and nothing
// is written. The game reads a saved file again before that timeline's next start.
class TimelineTab
{
public:
	struct Entry
	{
		std::string name; // the attack's playlist name = the file name
		std::string path;
		TimelineFile::Doc doc;              // what the tab shows and edits
		TimelineFile::Doc disk;             // the file as it is on disk (its check: diskProblems)
		std::vector<std::string> diskProblems; // not empty = the game refuses the file on disk; the tab shows it read-only
		std::string diskText;               // ToText(disk): doc differs = unsaved changes
		std::string text;                   // ToText(doc), as of the last change
		std::vector<std::string> problems;  // what the game would refuse if doc were saved now
		std::vector<TimelineFile::Doc> undo;
		TimelineFile::Doc committed;        // doc before the gesture now going on (one drag = one undo step)
		bool Dirty() const { return text != diskText; }
		bool Editable() const { return diskProblems.empty() || Dirty(); }
	};
	enum class Drag { None, Move, Start, End, Scrub };

	TimelineTab() = default;
	// Place keeps pointers into m_attacks: a copy would point into the original
	TimelineTab(const TimelineTab&) = delete;
	TimelineTab& operator=(const TimelineTab&) = delete;

	// it shows the workspace's selected actor (its id names its timeline folder; its file holds its body)
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, ActorWorkspace* workspace);
	// picks the editor's one selected actor (ActorWorkspace::Select): every tab shows it ("" = none)
	void SelectActor(const std::string& actorId);
	void Reload();               // every file again, from disk; an attack with unsaved changes keeps them
	void Tick(float seconds);    // playback, on the editor's fixed 60 Hz tick
	void Draw(ImVec2 origin, ImVec2 size);

	void Select(const std::string& name);
	const Entry* Selected() const;
	int SlowWindowCount(const std::string& name) const; // the slow wind-ups the game adds to this attack at load
	int DirtyCount() const; // every actor's timelines, the ones not on screen too
	// the display names of the actors those unsaved timelines belong to ("Enemy, Boss"): Save saves only the list on
	// screen, so the footer says whose files they are
	std::string DirtyActors() const;
	const std::string& Status() const { return m_status; }

	// The edits the panel and the lanes make (the mouse calls the same functions), on the selected attack.
	void SelectTrack(int index);
	void SelectClip(int index);
	void SetFrame(int frame);
	TimelineFile::Track* SelectedTrack();
	TimelineFile::Clip* SelectedClip();
	// a bar drag: grab at timeline frame `frame` (the bar is the selected track / clip), move the mouse to `frame`
	void BeginDrag(Drag mode, bool clip, int index, int frame);
	void DragTo(int frame);
	void EndDrag();
	void SetBarEnd(int frame);   // the selected track's end (its first frame off)
	void SetLength(int frames);  // the timeline's length; bars past it stay where they are and the check lists them
	void AddTrack(TimelineFile::Kind kind);
	void DuplicateTrack(int index);
	void DeleteTrack(int index);
	void AddClip(const std::string& clip);
	void DeleteClip(int index);
	void DeleteSelected(); // the selected bar, else the selected clip (Delete button / Delete key)
	void Undo();
	void Revert();               // drop the selected attack's changes
	bool Save();                 // false = refused: the problems are in Selected()->problems (and the log)
	// a new timeline of the selected actor: its stand animation as the one clip, no bars yet; unsaved until Save
	// (a file the game never saw). false = refused, `error` says why (no actor, an empty or used name)
	bool NewTimeline(const std::string& name, std::string& error);

private:
	// a timeline list as the tab left it: an actor picked again gets its unsaved changes and its selected file back
	struct Kept
	{
		std::vector<Entry> entries;
		int selected = 0;
	};

	void FollowSelection();      // another actor picked (here or in another tab), or its file saved: its timelines, its body
	void DropGoneActors();       // the kept lists of actors no longer in the workspace (logged when they held changes)
	Entry* Current();
	void Refresh(Entry& e);      // problems + slow wind-ups for doc as it is now
	void Commit();               // after this frame's edits: an undo step when a gesture ended, problems refreshed
	std::vector<std::string> ProblemsOf(const Entry& e) const;
	// enemy_attacks.json as it must read with these docs (attack name -> its doc): each attack's hit lines follow its
	// hitbox bars (a deleted bar's line goes, a new bar gets one); other attacks and keys stay as they are
	std::string SyncedSlowdownText(const std::vector<std::pair<std::string, const TimelineFile::Doc*>>& docs) const;
	void PlaceSlowWindows();     // the slow wind-ups the game would add, from the docs as the tab shows them
	float SpeedAt(const Entry& e, int frame) const;          // the timeline's play speed at a frame, wind-ups included
	int LaneFrames(const Entry& e) const;
	void HandleKeys();

	void DrawList(ImVec2 size);
	void DrawNewTimeline(); // the "+ New Timeline" button's name box
	void DrawBody(Entry& e, ImVec2 size);
	void DrawTransport(Entry& e);
	void DrawLanes(Entry& e);
	void DrawPreview(const Entry* e, ImVec2 pos, ImVec2 size); // null: the actor standing (it has no timelines)
	std::string NoTimelinesHint() const;
	void DrawInspector(Entry& e);
	void DrawTrackInspector(Entry& e, TimelineFile::Track& t);
	void DrawClipInspector(Entry& e, TimelineFile::Clip& c);
	void DrawProblems(const Entry& e);
	void ReadBody(); // the actor's body section (m_body) and the offer built from it, again from disk

	ActorWorkspace* m_ws = nullptr;
	std::vector<Entry> m_entries;
	int m_selected = 0;
	std::map<std::string, Kept> m_kept; // by actor id: the lists of the actors not on screen
	// Place keeps pointers into m_attacks: both are rebuilt together in Replace and never touched in between
	std::vector<EnemyAttackSlowdown::Attack> m_attacks;
	EnemyAttackSlowdown::Plan m_slow;
	std::string m_actorId, m_actorFile; // "" = no actors: the tab lists none
	bool m_followed = false; // FollowSelection has run once (the first actor may have the id "")
	std::filesystem::file_time_type m_actorSaveTime{}; // m_actorFile's save time when the body was read
	ActorBody::BodyDef m_body; // the actor's body section: its clips, model and boxes
	TimelineFile::Offer m_offer;  // the actor's names; a file's own params are added per file (OfferFor)
	nlohmann::json m_actorJson;   // the actor file as last read: which states play which file, their params
	TimelineFile::Offer OfferFor(const std::string& name) const;
	// every text in the tuning files, with its file: a hit other data names ("<attack>.<hit>") is looked up here
	// (read at Reload, so a drag doesn't read a dozen files every frame)
	std::vector<std::pair<std::string, std::string>> m_tuningTexts;
	// enemy_attacks.json as last read: read again only when its save time changes (not on every dragged frame)
	void ReadSlowdownFile();
	std::string m_slowdownText;
	bool m_slowdownReadable = false;
	std::filesystem::file_time_type m_slowdownStamp{};

	int m_track = -1;            // the selected bar: a track, or
	int m_clip = -1;             // a clip (only one of the two is >= 0)
	int m_frame = 0;             // the playhead, timeline frames
	bool m_playing = false;
	float m_frameAccum = 0.0f;
	char m_newName[64] = {};     // the New Timeline box's name, while it is open
	std::string m_newError;
	bool m_honourSpeed = true;   // play-speed windows and the slow wind-ups change the preview's speed, as in the game
	int m_blendFrames = 10;      // "Crossfade with previous" overlap

	Drag m_drag = Drag::None;
	bool m_dragClip = false;
	int m_dragIndex = -1;
	int m_dragGrab = 0;
	int m_dragStart0 = 0, m_dragEnd0 = 0, m_dragIn0 = 0;
	int m_laneFrames = 0;        // the ruler's scale, frozen while dragging so the lanes don't rescale under the mouse

	ModelPreview m_preview;
	std::string m_status;
};
