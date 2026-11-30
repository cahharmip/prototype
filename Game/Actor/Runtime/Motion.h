#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

class GameObject;

// A motion is what a timeline's tracking window asks of the body that plays it: something only code can do (turn
// toward the target, slide to a distance from it). Code registers each motion under a name, like a Task; a
// .timeline names one; the editor offers the registry's list, so a file can never ask for a motion no code runs.

// the numbers a tracking window carries, each window its own: one motion can end at a different distance in
// another attack
struct MotionNumbers
{
	float reach = 0.0f;    // metres, centre to centre: where the target stands when the window ends
	float warpGain = 0.0f; // share of the remaining distance error removed per frame
	float maxStep = 0.0f;  // metres per timeline frame at most, so the body slides instead of teleporting
};
enum class MotionNumber { Reach, WarpGain, MaxStep };

// What one motion remembers between frames on one body. Each motion file declares its own kind (derived from this)
// and how to make it, so a new stateful motion never edits this header.
struct MotionState
{
	virtual ~MotionState() = default;
};

// Every motion state of one body, one per memory key: the ids registered with the same key share one state
// (several names for one motion, as one body has one turn)
class MotionMemory
{
public:
	MotionState* Find(const std::string& key);
	MotionState* Add(const std::string& key, std::unique_ptr<MotionState> state); // kept for the body's life
private:
	std::map<std::string, std::unique_ptr<MotionState>> m_states;
};

// How a body turns for a motion: its own turn per frame, its wind-up twist, its neck. Only a body that has these
// numbers offers it, so a turning motion can never run on a body that would have to make them up.
class MotionTurner
{
public:
	virtual ~MotionTurner() = default;
	virtual void AimAtTarget(float yawOffsetDegrees) = 0; // turn toward the target + offset, at most its own turn per frame
	virtual float WindUpYawOffset() const = 0;      // degrees a twisting wind-up aims off the target at its lock
	virtual void KeepHeadTwist() = 0;               // a wind-up runs this frame: the head does not ease back yet
	virtual void TwistHead(float degrees) = 0;      // the neck's turn against the body's, so the face stays on target
};

// The body a motion moves; where it may step is the stage's (StageMover).
class MotionOwner
{
public:
	virtual ~MotionOwner() = default;
	virtual GameObject& MovedBody() = 0;
	virtual const GameObject* MotionTarget() const = 0; // null = nothing to track, the motion does nothing
	virtual MotionMemory& Memory() = 0;
	// null = this body does not turn for motions (its Tasks turn it): the motions that turn are not offered to it
	virtual MotionTurner* Turner() { return nullptr; }
};

struct MotionDef
{
	std::string id;          // what a .timeline names
	std::string description; // the editor's words for it
	std::vector<MotionNumber> reads; // the window's numbers this motion uses; the editor greys out the others
	// its state on each body: made once per body and memory key ("" = the id), handed to every call
	std::string memory;
	std::unique_ptr<MotionState> (*newState)() = nullptr;
	void (*apply)(MotionOwner& owner, MotionState& state, float t, const MotionNumbers& numbers) = nullptr; // t = 0..1 over the window
	// every frame outside the window (the engine's interpolation track); a held motion: only when its timeline
	// starts again or another one takes over
	void (*reset)(MotionOwner& owner, MotionState& state) = nullptr;
	bool turns = false; // it turns the body (MotionOwner::Turner): offered only to a body that has a turner
	// held: it runs on EVERY frame of its timeline, t held at 0 before the window and at 1 after it, so a motion that
	// spreads what is left of a gap finishes it on the first frame past the window even when the frames skip there
	bool held = false;
	bool Reads(MotionNumber n) const;
	const std::string& MemoryKey() const { return memory.empty() ? id : memory; }
	// this motion's state on `owner`, made on first use; every id with the same memory key gets the same one
	MotionState& StateOn(MotionOwner& owner) const;
};

// The one registry: id -> motion. Each motion adds ONE line to RegisterGameMotions (Game/Actor/Motions/MotionList.cpp).
class MotionRegistry
{
public:
	// false = refused (logged, asserts in a debug build): an empty id, a missing function, or an id already taken
	static bool Register(MotionDef def);
	static const MotionDef* Find(const std::string& id); // null = no such motion
	static std::vector<std::string> Ids();               // registration order
	// the ones a body can run: the turning motions only for a body that turns for motions (registration order)
	static std::vector<std::string> IdsFor(bool bodyTurns);
	static void RegisterGameMotions(); // once at start-up, before any timeline loads
};
