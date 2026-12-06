#pragma once
#include "Actor.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// The actor file (Game/Assets/Actors/<id>.actor.json): stats, input actions, effects, events, behavior.
// Q-13: a broken file is REFUSED, with one message that lists every problem (never a silent fallback, never the
// first problem only). References are by stable id and checked here: an unknown id is a problem, not a default.
// Format (version 1):
//   { "version": 1, "id": "player", "name": "Player",
//     "stats":        [ { "id": "hp", "name": "HP", "unit": "", "min": 0, "max": 10, "default": 10 } ],
//                     (files from before the rename: "attributes", "base" for "default", "attribute" in rows: still read)
//     "inputActions": [ { "id": "counter", "name": "Counter", "buttons": ["L", "Circle"], "bufferFrames": 10 }, ... ]
//                     (file order = which one wins two presses on the same tick)
//     "effects":      [ { "id": "rush", "name": "Adrenaline Rush", "tag": "Rush", "durationFrames": 600, "clock": "world",
//                         "maxStacks": 3, "modifiers": [ { "stat": "moveSpeed", "op": "multiplyPerStack", "amount": 0.25 } ] } ],
//                     an axis: { "id": "move", "name": "Move", "axis": { "up": ["W"], "down": ["S"], "left": ["A"], "right": ["D"],
//                                "stick": "Left" }, "bufferFrames": 0 }   (rows ask only "held")
//     "events":       [ { "id": "PerfectDodged", "name": "Perfect dodge", "lifetime": "tick", "clock": "world" } ],
//     "hitRules":     [ { "when": [rows], "hitType": "Absorbed|PerfectDodge|Counter" } ]   how the body classifies a hit (first wins)
//     "staggerWhen":  [rows]   a hit adds stagger only while every row holds (none = always)
//     "counterBoxWhen": [rows] its "counter" colliders are on while every row holds (none = never on)
//     "verdictReactions": [ { "event": "StaggerBroke", "when": [rows], "reaction": "hurt", "hold": "counter",
//                       "post": "Staggered", "replay": "hurt", "replayWhen": [rows] } ]   what the body does with a verdict
//                     both may use a "hit" row: { "hit": "counterMove" } (the hit reaching the body), nothing else may
//     "modes":        [ { "id": "rushGain", "name": "Rush gain", "default": "auto", "headlessFlag": "--rush-mode",
//                         "options": [ { "id": "auto", "name": "Auto-gain" }, { "id": "store", "name": "Store button" } ] } ]
//                     tester switches (the F1 panel flips them mid-fight; a headless run picks one with the flag)
//     "body":         read by the body (ActorBody), not here: model, clips, colliders
//     "behavior": { "isReadInput": true, "layers": [ { "id": "main", "name": "Main", "initial": "neutral", "fallback": "neutral",
//         "states": [ { "id", "name", "parent", "group", "task", "tuning", "params": [ { "id", "name", "type", "default", "keepOnRestart" } ],
//                       "require": [rows], "leaveWhen": [rows] | "always" | "never", "forced", "restartable", "final",
//                       "exit": [rows], "onEnter": [actions], "reactions": [ { "when": [rows], "do": [actions] } ] } ] } ] } }
//   rows:    { "input": "attack", "is": "pressed|held|released" }   { "stat": "hp", "op": "<=", "value": 0 }
//            { "effect": "rush" }   { "effect": "rush", "op": ">=", "stacks": 3 }   { "current": "canAction", "value": true }
//            { "event": "PerfectDodged" }   { "taskDone": true }   { "mode": "rushGain", "is": "store" }   any row: "not": true
//   actions: { "do": "AddEffect|RemoveEffect", "effect": id }   { "do": "Post", "event": id, "to": "self|director" }
//            { "do": "Consume", "event": id }   { "do": "SetParam", "param": id, "value": v }   { "do": "ClearInputBuffer" }
struct ActorLoadContext
{
	// events other systems post to actor boards (the Status resolver's verdicts): rows may wait for them
	std::vector<std::string> externalEvents;
	// false: the caller starts the behaviors itself, after it gave each actor its body (a Task's Enter plays on it)
	bool startBehavior = true;
};

std::unique_ptr<ActorRuntime> LoadActorText(const std::string& text, const std::string& fileLabel, const ActorLoadContext& ctx,
	std::vector<std::string>& problems);
std::unique_ptr<ActorRuntime> LoadActorFile(const std::string& path, const ActorLoadContext& ctx, std::vector<std::string>& problems);

// an actor file that does not run, with every problem it has, never only the first. The log and the title screen both
// show it through Heading() + one "- <problem>" line each, so the two always read the same.
struct RefusedActorFile
{
	// `file` is UTF-8 (what the log's converter and the title's font read): a path from the file system converts
	// right whatever its letters, where the narrow path the loader opens is in the system code page
	explicit RefusedActorFile(const std::filesystem::path& path);
	std::string file;
	std::vector<std::string> problems;
	std::string Heading() const; // "ACTOR REFUSED <file> (<n> problems, nothing of it runs):"
};
// one log message: the heading, then "  - <problem>" per line
void LogRefusedActor(const RefusedActorFile& refused);

// every *.actor.json in the folder (a missing folder = 0 actors). Each call logs each refused file it finds, with all
// its problems (and adds it to `refused` when given); the ones that load are returned, started.
std::vector<std::unique_ptr<ActorRuntime>> LoadActorFolder(const std::string& folder, const ActorLoadContext& ctx,
	std::vector<RefusedActorFile>* refused = nullptr);
