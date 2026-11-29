#pragma once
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
const char* MotionNumberKey(MotionNumber n); // the .timeline key it is written under

// What a motion remembers between frames, per body. A hit stop plays the same t again, and the guard against
// turning twice spans windows, so every name that runs the same math shares one value, as one body has one turn.
struct MotionMemory
{
	float lastTwistProgress = -1.0f; // the twisting wind-ups (body aims off the target, the head stays on it)
	float lastFaceProgress = -1.0f;  // face the target and slide to the reach
};

// The body a motion moves. Its owner says how it turns and twists; where it may step is the stage's (StageMover).
class MotionOwner
{
public:
	virtual ~MotionOwner() = default;
	virtual GameObject& MovedBody() = 0;
	virtual const GameObject* MotionTarget() const = 0; // null = nothing to track, the motion does nothing
	virtual MotionMemory& Memory() = 0;
	virtual void AimAtTarget(float yawOffsetDegrees) = 0; // turn toward the target + offset, at most its own turn per frame
	virtual float WindUpYawOffset() const = 0;      // degrees a twisting wind-up aims off the target at its lock
	virtual void KeepHeadTwist() = 0;               // a wind-up runs this frame: the head does not ease back yet
	virtual void TwistHead(float degrees) = 0;      // the neck's turn against the body's, so the face stays on target
};

struct MotionDef
{
	std::string id;          // what a .timeline names
	std::string description; // the editor's words for it
	std::vector<MotionNumber> reads; // the window's numbers this motion uses; the editor greys out the others
	void (*apply)(MotionOwner& owner, float t, const MotionNumbers& numbers) = nullptr; // t = 0..1 over the window
	void (*reset)(MotionOwner& owner) = nullptr; // every frame outside the window (the engine's interpolation track)
	bool Reads(MotionNumber n) const;
};

// The one registry: id -> motion. Each motion adds ONE line to RegisterGameMotions (Game/Actor/Motions/MotionList.cpp).
class MotionRegistry
{
public:
	static void Register(MotionDef def);
	static const MotionDef* Find(const std::string& id); // null = no such motion
	static std::vector<std::string> Ids();               // registration order
	static void RegisterGameMotions(); // once at start-up, before any timeline loads
};
