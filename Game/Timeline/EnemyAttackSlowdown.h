#pragma once
#include "../../Engine/Component/Timeline.h"
#include "TimelineFile.h"
#include <string>
#include <vector>

// The frames right before each enemy hit's collider opens play slower, so the wind-up of every hit reads, except
// swipe hits ("the swipe is a very slow move already"). How many frames and how slow is data:
// Game/Assets/Tuning/enemy_attacks.json. Where each collider opens stays the attack's own .timeline file; this only
// adds play-speed windows (PlaySpeedTrack) to the BUILT timelines, placed from each hit's collider frame, so a hit
// moved in its file takes its slow wind-up with it.
// Clock: the window is counted in the attack's timeline frames; at playSpeed s it lasts frames / s world ticks.
// The file names the actor whose timelines it covers ("actor": "enemy"): for any other actor it places nothing and
// refuses nothing, so another actor's timelines are never held to the enemy's hit list.
namespace EnemyAttackSlowdown
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_attacks.json";

	// one hit = one collider window of the attack, [start, end) in 60 Hz timeline frames
	struct Hit
	{
		std::string id;
		int colliderStart = 0;
		int colliderEnd = 0;
		bool swipe = false; // the hit is the swipe clip (its .timeline says so): this file must say so too
	};
	struct Attack
	{
		std::string timeline;       // its playlist name = its key in the file
		Timeline* target = nullptr; // the built timeline; its own play-speed windows are read from it
		std::vector<Hit> hits;
		bool refused = false;       // its timeline file was refused: its entry in this file is skipped, not checked
	};

	// a play-speed window, the timeline's own or a placed slow one, [start, end) in timeline frames
	struct Window
	{
		int start = 0, end = 0;
		float speed = 1.0f;
	};
	struct Placed
	{
		const Attack* attack = nullptr;
		std::string hit;
		Window window;
		std::string note; // how the window was placed, for the log
	};
	struct Plan
	{
		bool covers = false; // the file names the actor asked about (else nothing below is filled)
		std::vector<Placed> windows;
		std::vector<std::string> swipes;   // "<timeline>/<hit>" that get no window
		std::vector<std::string> problems; // not empty = refused
	};

	// an attack's hits are its hitbox windows, in file order; its own play-speed windows (the slow ones are placed
	// around them)
	std::vector<Hit> HitsOf(const TimelineFile::Doc& doc);
	std::vector<Window> OwnWindowsOf(const TimelineFile::Doc& doc);

	// Reads the file and places one slow window per non-swipe hit of `actorId`'s attacks; adds nothing. `own` = each
	// attack's own play-speed windows, in the order of `attacks` (the editor reads them from the files, the game from
	// the timelines).
	Plan Place(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks, const std::vector<std::vector<Window>>& own);
	// Place on the file's text read earlier (the editor keeps it while a bar is dragged); readable = false: the file
	// could not be opened
	Plan PlaceText(bool readable, const std::string& text, const std::string& actorId, const std::vector<Attack>& attacks,
		const std::vector<std::vector<Window>>& own);

	// Place, then the windows are added to the timelines (one log line each).
	// false = refused (every problem in one message) or the file covers another actor: NO window is added, so the
	// attacks keep their authored speed.
	bool Apply(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks);

	// A reloaded attack: the whole file is checked again (Place, with `own` read from the files), then only
	// attacks[index]'s windows are added to its timeline. false = refused: `problems` filled, nothing added.
	bool ApplyOne(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks,
		const std::vector<std::vector<Window>>& own, size_t index, std::vector<std::string>& problems);
}
