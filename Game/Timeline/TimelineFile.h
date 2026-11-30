#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"
#include "../Actor/Runtime/Motion.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class Animator;
class BaseCollider;

// A timeline as data (<name>.timeline, strict JSON) instead of a C++ class, so a designer's change to a window is a
// file edit the game reads at load, never a rebuild. The tracks are the kinds the C++ timelines used:
//   clips      the animation: clips in a row, the later one crossfades in where two overlap (AnimationTimelineTrack)
//   "hitbox"   an attack box is on in [start, end) and off outside it (StateTimelineTrack<bool>)
//   "tracking" a registered motion (MotionRegistry) moves the owner toward its target, t = 0..1 over [start, end)
//              (InterpolationTimelineTrack); the window carries how far from the target it ends (reach) and how
//              fast it may slide there
//   "playSpeed" the timeline plays `speed` timeline frames per tick in [start, end) (PlaySpeedTrack)
//   "param"    a state param (an on / off value the state declares) is on in [start, end) and off outside it
//              (StateTimelineTrack<bool>): what the state's rows read, e.g. its cancel window or its armor
// Clock: every frame number is a 60 Hz TIMELINE frame. A play-speed window (and the time scale) changes how many
// world ticks a frame lasts, never which frame a window opens on.
// The file names a hitbox (one of the owner's attack colliders), a motion (by its registered id) or a param (one the
// states that play the file declare); the owner binds the hitbox and param names, the registry runs the motions on
// the owner, so the file can never reach what none of them offers. Tracks are added in file order, the animation last.
// The editor writes the same format (ToText) and checks it with the same functions before it saves.
namespace TimelineFile
{
	enum class Kind { Hitbox, Tracking, PlaySpeed, Param };

	// what the check accepts (the editor's fields are held to the same ranges)
	namespace Limits
	{
		// a minute of timeline: far past any attack, short enough that a typo'd extra digit is caught
		constexpr int kMaxFrames = 3600;
		// slower than this an attack would look frozen; faster, its frames would be skipped
		constexpr float kSpeedMin = 0.05f, kSpeedMax = 10.0f;
		// a tracking window ends between touching the target and the far side of the arena
		constexpr float kReachMin = 0.1f, kReachMax = 10.0f;
		// more than the whole error per frame would overshoot the reach
		constexpr float kWarpGainMin = 0.0f, kWarpGainMax = 1.0f;
		// a metre per frame (60 m/s) already reads as a teleport
		constexpr float kMaxStepMin = 0.0f, kMaxStepMax = 1.0f;
	}
	const char* KindName(Kind kind); // the file's word for it

	// a tracking window's numbers, per window: the same motion can end at a different distance in another attack
	using Reach = MotionNumbers;

	struct Clip
	{
		std::string clip; // the name the clip was loaded under (ResourceManager)
		int start = 0;    // timeline frame where clip frame clipIn plays
		int clipIn = 0;   // clip frames used: [clipIn, clipOut)
		int clipOut = 0;
		int End() const { return start + (clipOut - clipIn); }
	};
	struct Track
	{
		Kind kind = Kind::Hitbox;
		std::string id;       // stable: other data names a hit as "<timeline>.<id>"
		int start = 0;        // [start, end) in timeline frames
		int end = 0;
		std::string hitbox;   // hitbox: which attack box
		bool swipe = false;   // hitbox: this hit is the swipe clip (it gets no slow wind-up)
		std::string tracking; // tracking: which motion (its registered id)
		Reach reach;          // tracking: its numbers
		float speed = 1.0f;   // playSpeed: timeline frames per tick
		std::string param;    // param: which state param it turns on
		std::string note;     // free text for the people reading the file
	};
	struct Doc
	{
		std::string displayName;
		int length = 0; // timeline frames
		bool loop = false;
		std::vector<Clip> clips;
		std::vector<Track> tracks;
	};

	// The file alone: every key known, present, the right type, in range; no two windows on one target overlap.
	// false = every problem listed (field + why); `doc` then holds only what could be read.
	bool Read(const std::string& path, Doc& doc, std::vector<std::string>& problems);
	bool Parse(const std::string& text, Doc& doc, std::vector<std::string>& problems); // Read, on text in memory

	// The text the editor saves: one clip / track per line, numbers written so they read back exactly
	std::string ToText(const Doc& doc);

	// The names an owner offers a file, and each clip's length in frames (-1 = no such clip)
	struct Offer
	{
		std::vector<std::string> hitboxes; // its attack colliders
		std::vector<std::string> tracking; // the registered motions this owner's body can run
		std::vector<std::string> params;   // the bool params of the states that play the file (none: no param track)
		std::function<int(const std::string& clip)> clipFrames;
	};
	// Read, then every name and clip range checked against the offer; the problems of both kinds in one list, so one
	// run shows everything wrong with a file. The game (Load) and the editor's tab call this same check.
	bool Check(const std::string& path, const Offer& offer, Doc& doc, std::vector<std::string>& problems);
	bool CheckText(const std::string& text, const Offer& offer, Doc& doc, std::vector<std::string>& problems);

	struct Bindings
	{
		Animator* animator = nullptr;
		std::vector<std::pair<std::string, BaseCollider*>> hitboxes; // attack collider id -> its box
		MotionOwner* motions = nullptr; // the body the registered motions move; null = no tracking track is offered
		std::vector<std::pair<std::string, std::function<void(bool)>>> params; // state param id -> its writer
	};

	// Check against the bindings' names, the registered motions and the loaded clips, then the built Timeline (the
	// caller owns it). nullptr = refused: every problem in `problems`, nothing logged (the caller says whose file
	// it is: a Task's refusal joins its actor's).
	Timeline* Build(const std::string& path, const Bindings& bindings, Doc& doc, std::vector<std::string>& problems);
	// Build; nullptr = refused: ONE log message with the file and every problem.
	Timeline* Load(const std::string& path, const Bindings& bindings, Doc& doc);
}
