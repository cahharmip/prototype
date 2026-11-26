#pragma once
#include "../Engine/Library/nlohmann/json.hpp"
#include "../Game/Actor/Runtime/ActorFile.h"
#include <functional>
#include <string>
#include <vector>

// The editor's side of the actor files (Game/Assets/Actors/<id>.actor.json). No ImGui in here: the panels draw,
// this owns the documents, the undo history, the verdict and the file bytes.
//
// Format-driven: a document is the file's JSON in the file's own key order (ordered_json). The editor changes only
// the keys a panel edits and keeps everything else as it was, so keys it does not know (states added by the state
// branches, future sections) survive a save untouched.
//
// The verdict is the GAME's: every document goes through LoadActorText (the loader DemoScene runs) with the game's
// Task registry and the Status resolver's verdict events. On top, the editor checks the sections it owns and the
// game does not read yet (model, animations, timelines, colliders: S2b reads them). Both land in ONE problem list.
using OrderedJson = nlohmann::ordered_json;

// Sections the Actor tab owns (keys the game's loader ignores today):
//   "model":      { "file": "Game/Assets/Model/x.model", "material": "Game/Assets/Materials/x.mat.json", "scale": 0.01 }
//   "animations": [ { "id": "idle", "name": "Idle", "file": "Game/Assets/Animations/.../x.anim" } ]
//   "timelines":  [ { "id": "idle", "name": "Idle" } ]
//   "colliders":  [ { "id": "body", "name": "Body", "bone": "mixamorig:Spine1", "shape": "capsule" | "sphere",
//                     "radius": 0.25, "halfHeight": 0.3, "offset": [0, 0, 0] } ]   (radius / halfHeight in metres,
//                     offset in the bone's own units)
namespace ActorFormat
{
	// where a key goes when the editor adds it, so new keys land in the same place in every file (diff-friendly)
	const std::vector<std::string>& TopLevelOrder();
	const std::vector<std::string>& EntryOrder(const std::string& list); // "attributes", "effects", "colliders" ...

	// writes `value` at `key`: in place when the key exists, else at its canonical position
	void Set(OrderedJson& object, const std::string& key, OrderedJson value, const std::vector<std::string>& order);

	// the canonical text: 2-space indent, small scalar-only objects / lists on one line (rows, offsets, buttons),
	// one trailing newline. Loading this text and writing it again gives the same bytes.
	std::string Write(const OrderedJson& doc);
}

struct ActorDocument
{
	std::string path;              // where it lives / will be saved
	std::string diskText;          // the bytes on disk as last read or saved ("" = a new actor, never saved)
	std::string savedText;         // Write() of what is on disk: a hand-formatted file is not "changed" by loading
	OrderedJson doc;               // the document (empty when refused)
	bool refused = false;          // the file itself did not load (not JSON, or the game refuses it): read-only
	std::vector<std::string> problems; // the current verdict: empty = the game loads it
	bool dirty = false;            // Write(doc) differs from savedText

	std::string Id() const;
	std::string Name() const;
};

class ActorWorkspace
{
public:
	// what the game hands its loader (D-02 order: the Status resolver's verdict events). The bone list comes from
	// the model file (the preview's mesh cache), for the collider check.
	using BoneLister = std::function<std::vector<std::string>(const std::string& modelFile)>;
	void Configure(ActorLoadContext context, BoneLister bones) { m_context = std::move(context); m_bones = std::move(bones); }
	const ActorLoadContext& Context() const { return m_context; } // the Behavior tab offers its verdict events as words

	void LoadFolder(const std::string& folder); // every *.actor.json, sorted; drops unsaved changes and the undo history
	const std::string& Folder() const { return m_folder; }

	int Count() const { return (int)m_docs.size(); }
	const ActorDocument& At(int i) const { return m_docs[i]; }
	int Find(const std::string& id) const;

	// every change: a snapshot for undo, the change, the new verdict. Refused documents are never changed.
	void Edit(int actor, const std::function<void(OrderedJson&)>& change);
	bool CanUndo() const { return !m_undo.empty(); }
	void Undo();
	int AddActor(const std::string& displayName); // a new, unsaved actor with a fresh stable id; returns its index

	bool AnyDirty() const;
	int DirtyCount() const;
	// writes every changed actor. Refused as a whole when any of them has problems: nothing is written, and
	// `message` lists every problem of every actor (Q-13: one message, all of it).
	bool SaveAll(std::string& message);

	std::vector<std::string> Validate(const OrderedJson& doc, const std::string& label) const;

	// the stable id for a new entry / actor: the name in lower case, '_' for the rest, made unique against `taken`
	static std::string MakeId(const std::string& name, const std::vector<std::string>& taken);

private:
	void Refresh(ActorDocument& d) const; // verdict + dirty
	bool LoadOne(const std::string& path, ActorDocument& out) const;

	std::string m_folder;
	std::vector<ActorDocument> m_docs;
	std::vector<std::vector<ActorDocument>> m_undo;
	ActorLoadContext m_context;
	BoneLister m_bones;
};
