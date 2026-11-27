#pragma once
#include "ActorDocument.h"
#include <string>
#include <vector>

// The Behavior tab's edits on an actor document's "behavior" section. No ImGui in here: the tab draws, these
// functions change the JSON (the editor self-check drives the same functions the buttons call).
//
// Format-driven: the keys are the game loader's (Game/Actor/Runtime/ActorFile.h). A state's keys the tab does not
// edit (a Task's "tuning", keys a later slice adds) are kept as they are. New keys land at a canonical place.
namespace BehaviorFormat
{
	// one entry a designer can pick: the stable id (what the file stores) and what the designer reads
	struct Pick
	{
		std::string id;
		std::string name;
	};

	// what the selected actor offers a behavior (D-52: the actor comes first and supplies the words)
	struct Vocabulary
	{
		bool readInput = false;     // D-53: input rows only when the behavior reads input
		std::vector<Pick> inputs;   // the actor's input actions
		std::vector<Pick> attributes;
		std::vector<Pick> effects;
		std::vector<Pick> events;   // the actor's own, then the ones the Status resolver posts (verdicts)
		size_t ownEvents = 0;       // how many of `events` the actor declares (only those can be sent: they carry a lifetime)
		std::vector<Pick> params;   // every state param of the layer (a "current state" row asks whichever is current)
		std::vector<Pick> modes;    // the actor's tester modes (Rush gain ...)
		std::vector<std::vector<Pick>> modeOptions; // per mode, in `modes` order: its options (Auto-gain, Store button)
		const std::vector<Pick>& OptionsOf(const std::string& modeId) const; // empty when the mode is unknown
		std::vector<std::string> tasks; // the game's registered Tasks (the editor links the game's registry)
		std::string NameOf(const std::vector<Pick>& list, const std::string& id) const; // the id itself when unknown
	};
	Vocabulary Collect(const OrderedJson& doc, int layer, const ActorLoadContext& context);

	const std::vector<std::string>& StateOrder(); // where a key the tab adds goes on a state
	const std::vector<std::string>& LayerOrder();

	// read access ("" / null / -1 when the document has no such thing)
	const OrderedJson* Layers(const OrderedJson& doc);
	const OrderedJson* States(const OrderedJson& doc, int layer);
	std::string Text(const OrderedJson& j, const char* key);
	int IndexOf(const OrderedJson& states, const std::string& id);
	int ParentOf(const OrderedJson& states, int state); // index of its parent group, -1 = top level
	int Depth(const OrderedJson& states, int state);
	int SubtreeEnd(const OrderedJson& states, int state); // one past its last descendant (children follow their group)

	// edits (each returns what the tab selects next; -1 = nothing changed)
	int AddLayer(OrderedJson& doc, const std::string& name);
	// a new state (or group) right after `after`'s block, under `parent` (-1 = top level). A new state is a TODO
	// until someone picks its Task (D-05). The first leaf of a layer becomes where it starts.
	int AddState(OrderedJson& doc, int layer, const std::string& name, bool group, int parent, int after);
	// moves the state with its children past its previous / next sibling: priority = list order, and a group's
	// children must stay right after it (the loader needs a parent listed before its children)
	int MoveState(OrderedJson& doc, int layer, int state, int direction);
	// moves the state (with its children) under another group (-1 = top level), at the end of that group
	int SetParent(OrderedJson& doc, int layer, int state, int parent);
	bool IsUnder(const OrderedJson& states, int state, int ancestor);
	bool CanRemove(const OrderedJson& states, int state); // a leaf, or a group with nothing under it
	int RemoveState(OrderedJson& doc, int layer, int state);

	// a state's key, written at its canonical place (or removed when `value` is null)
	void SetStateKey(OrderedJson& state, const std::string& key, const OrderedJson& value);
	// a row list on a state ("require", "exit", "leaveWhen") or a reaction's "when"
	void AddRow(OrderedJson& owner, const char* list, OrderedJson row);

	// rows and actions as the designer reads them (Q-41): "Attack pressed", "HP <= 0", "Add effect Adrenaline Rush"
	std::string RowText(const OrderedJson& row, const Vocabulary& v);
	std::string ActionText(const OrderedJson& action, const Vocabulary& v, const OrderedJson& state);
	enum class RowKind { Input, Attribute, Effect, Current, Event, TaskDone, Mode, Unknown };
	RowKind KindOf(const OrderedJson& row);

	// not problems (the game loads these), but things the designer should know before a run
	std::vector<std::string> Warnings(const OrderedJson& doc);

	// "behavior.layers[1].states[3] (x).require[0]: ..." -> layer 1, state 3 (the sheet marks that row)
	bool ProblemPlace(const std::string& problem, int& layer, int& state);
	// the same problem with its place in designer words (Q-41): "Action > Taunt > Enters when, row 3: unknown effect"
	std::string Readable(const std::string& problem, const OrderedJson& doc);
	// does the row point at something the actor has? (a chip of an unknown one is drawn as broken)
	bool Known(const OrderedJson& row, const Vocabulary& v);
}
