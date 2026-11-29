#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"
#include <string>
#include <utility>
#include <vector>

class Animator;
class BaseCollider;

// A timeline as data (<name>.timeline, strict JSON) instead of a C++ class, so a designer's change to a window is a
// file edit the game reads at load, never a rebuild. The tracks are the kinds the C++ timelines used:
//   clips      the animation: clips in a row, the later one crossfades in where two overlap (AnimationTimelineTrack)
//   "hitbox"   an attack box is on in [start, end) and off outside it (StateTimelineTrack<bool>)
//   "tracking" the owner turns / slides toward its target, t = 0..1 over [start, end) (InterpolationTimelineTrack)
//   "playSpeed" the timeline plays `speed` timeline frames per tick in [start, end) (PlaySpeedTrack)
// Clock: every frame number is a 60 Hz TIMELINE frame. A play-speed window (and the time scale) changes how many
// world ticks a frame lasts, never which frame a window opens on.
// The file names a hitbox or a tracking behaviour; the owner binds those names to its colliders and functions, so
// the file can never reach what the owner doesn't offer. Tracks are added in file order, the animation last.
namespace TimelineFile
{
	enum class Kind { Hitbox, Tracking, PlaySpeed };
	const char* KindName(Kind kind); // the file's word for it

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
		std::string tracking; // tracking: which behaviour
		float speed = 1.0f;   // playSpeed: timeline frames per tick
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

	// The names an owner offers a file, and each clip's length in frames (-1 = no such clip)
	struct Offer
	{
		std::vector<std::string> hitboxes;
		std::vector<std::string> tracking;
		std::function<int(const std::string& clip)> clipFrames;
	};
	// Read, then every name and clip range checked against the offer; the problems of both kinds in one list, so one
	// run shows everything wrong with a file. The game (Load) and the editor's tab call this same check.
	bool Check(const std::string& path, const Offer& offer, Doc& doc, std::vector<std::string>& problems);

	struct Slot
	{
		InterpolationTimelineTrack::ApplyFunc apply;
		InterpolationTimelineTrack::ResetFunc reset; // called on every frame outside the window, like the C++ tracks
	};
	struct Bindings
	{
		Animator* animator = nullptr;
		std::vector<std::pair<std::string, BaseCollider*>> hitboxes;
		std::vector<std::pair<std::string, Slot>> tracking;
	};

	// Check against the bindings' names and the loaded clips, then the built Timeline (the caller owns it).
	// nullptr = refused: ONE log message with the file and every problem.
	Timeline* Load(const std::string& path, const Bindings& bindings, Doc& doc);
}
