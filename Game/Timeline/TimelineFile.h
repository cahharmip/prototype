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
//   "vfx"      an effect (Game/Assets/Vfx/<effect>.vfx.json) plays once when the playhead reaches `start`, at the
//              owner's feet + offsetY, facing its way, at `scale` (EventTimelineTrack); `end` only sizes the bar
//   "bodyReaction" the owner's body reactions play their clip part of `reaction` (hurt, countered: a bend, a ragdoll)
//              from `start`, t = 0..1 (InterpolationTimelineTrack). The reactions say how long they take; `end` is
//              the most they may: the window is [start, min(end, start + their length))
// Clock: every frame number is a 60 Hz TIMELINE frame. A play-speed window (and the time scale) changes how many
// world ticks a frame lasts, never which frame a window opens on.
// The file names a hitbox (one of the owner's attack colliders), a motion (by its registered id) or a param (one the
// states that play the file declare); the owner binds the hitbox and param names, the registry runs the motions on
// the owner, so the file can never reach what none of them offers. Tracks are added in file order, the animation last.
// The editor writes the same format (ToText) and checks it with the same functions before it saves.
namespace TimelineFile
{
	enum class Kind { Hitbox, Tracking, PlaySpeed, Param, Vfx, BodyReaction };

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
		// an effect placed from under the floor to above the enemy's head; shrunk to a speck or grown past the arena
		constexpr float kVfxOffsetMin = -2.0f, kVfxOffsetMax = 8.0f;
		constexpr float kVfxScaleMin = 0.1f, kVfxScaleMax = 10.0f;
	}
	constexpr const char* kVfxFolder = "Game/Assets/Vfx/";
	// every effect a vfx bar may name: the <name>.vfx.json files in kVfxFolder (what VfxLibrary loads)
	std::vector<std::string> VfxNames();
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
		std::string tracking; // tracking: which motion (its registered id)
		Reach reach;          // tracking: its numbers
		float speed = 1.0f;   // playSpeed: timeline frames per tick
		std::string param;    // param: which state param it turns on
		std::string effect;   // vfx: which effect
		float offsetY = 0.0f; // vfx: metres above the owner's feet
		float scale = 1.0f;   // vfx: the effect's size
		std::string reaction; // bodyReaction: which reaction kind (HitReaction::KindName)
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
		std::vector<std::string> vfx;      // the effects it can play (none: no vfx track)
		std::vector<std::string> reactions; // the body reaction kinds it plays (none: no bodyReaction track)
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
		// plays an effect at the owner (effect, offsetY, scale); null = no vfx track is offered
		std::function<void(const std::string&, float, float)> vfx;
		// the owner's body reactions (its BodyReactionSet), by kind name; no names = no bodyReaction track is offered
		struct Reactions
		{
			std::vector<std::string> names;
			std::function<int(const std::string& reaction)> frames;                  // how long they take for that kind
			std::function<void(const std::string& reaction, float progress)> apply;  // their clip part at t = 0..1
			std::function<void()> clear;                                             // the window left: back to the pose
		} reactions;
	};

	// Check against the bindings' names, the registered motions and the loaded clips, then the built Timeline (the
	// caller owns it). nullptr = refused: every problem in `problems`, nothing logged (the caller says whose file
	// it is: a Task's refusal joins its actor's).
	Timeline* Build(const std::string& path, const Bindings& bindings, Doc& doc, std::vector<std::string>& problems);
	// Build; nullptr = refused: ONE log message with the file and every problem.
	Timeline* Load(const std::string& path, const Bindings& bindings, Doc& doc);
}
