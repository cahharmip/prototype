#pragma once
#include "../Data/ISectionReader.h"
#include <string>
#include <vector>

// Every number the camera uses, from Game/Assets/Tuning/camera.json (read with BadassData's DataFile). Every second /
// Hz here runs on REAL time (the file says "clock": "real"): the camera keeps moving through hit stop and slow
// motion. The defaults below are the shipped values, so a key the file leaves out changes nothing; a key outside its
// range is clamped, and every problem is one warning in the log.
struct CameraTuning : public ISectionReader
{
	// where the game starts: the lens, the free camera's first pitch, and how long a state change blends
	struct View
	{
		float fovDeg = 70.0f;              // vertical field of view at rest (a roar's FOV blend starts and ends here)
		float startPitchDeg = 15.0f;       // the free camera's pitch when the game starts
		float enterBlendSeconds = 0.2f;    // free <-> lock-on: the swing from the old framing into the new one
	};
	// the free camera: the player turns it with the mouse / right stick, it orbits his chest
	struct FreeOrbit
	{
		float mouseDegPerCount = 0.15f;    // degrees per mouse count
		float padDegPerSec = 150.0f;       // degrees per second at full right-stick tilt
		float distance = 3.0f;             // m from the pivot when not locked on
		float pivotHeight = 1.0f;          // m above the feet: it looks at the chest, not at the feet
		float maxPitchDeg = 15.0f;         // stops short of the pole, where the yaw has no direction and the view flips
		float minPitchDeg = -70.0f;        // never an up-from-underground angle
	};
	// what is SHOWN trails the target by these springs (seconds to about catch up, 0 = rigid); the input stays exact
	struct FollowDamping
	{
		float pivotGroundSeconds = 0.12f;  // short: the player never drifts far off centre
		float pivotHeightSeconds = 0.25f;  // slower: jumps and hit bounces don't jerk the view
		float angleSeconds = 0.0f;         // free look yaw / pitch: 0 = the mouse 1:1 (aim must match the move direction)
		float distanceSeconds = 0.2f;
	};
	// the spring arm: the eye never goes through a wall
	struct Collision
	{
		bool enabled = true;
		float probeRadius = 0.25f;         // the camera's size: keeps the near plane (corner 0.18 m at FOV 70) off the wall
		float chestHeight = 1.0f;          // m: the lock-on root, and the start of the ray that checks the look point
		float growBackSeconds = 0.35f;     // a wall that is gone again: the arm grows back slowly
		bool enemyBlocks = false;          // off: the bodies fade instead of pushing the arm in
		float rootJumpReset = 1.0f;        // m in one tick: a root that jumps this far restarts the arm (a state switch, not a leap)
	};
	// a body too close to the eye dithers out: gone at goneAt metres from its surface, solid from solidFrom
	struct OcclusionFade
	{
		float goneAt = 0.15f;
		float solidFrom = 0.6f;
	};
	// a counter's first beat: a zoom bump, a yaw nudge and a shake, all back at 0 when they end
	struct CounterImpact
	{
		float shakeSeconds = 0.5f;
		float shakeAmplitude = 1.0f;       // m the pivot moves
		float shakeFrequency = 8.0f;       // the noise's base speed
		int shakeOctaves = 2;
		float zoomSeconds = 0.6f;
		float zoomAmount = 1.2f;           // m closer at the bump's peak
		float yawDeg = 0.0f;               // extra yaw at the peak
	};
	// a counter's side shot (beats 2-3): framed across the two fighters
	struct CounterShot
	{
		float yawOffsetDeg = 90.0f;        // from the attacker -> victim line
		float pitchDeg = 8.0f;
		float distance = 3.5f;
		float height = 1.0f;               // m above the fighters' middle
		float blendInSeconds = 0.25f;
		float blendOutSeconds = 0.5f;
	};
	// the victory focus: a slow orbit around the fallen
	struct EventFocus
	{
		float distance = 5.0f;             // at the end of the blend
		float blendSeconds = 0.8f;
		float height = 2.0f;               // m above the target's feet
		float pitchDeg = 5.0f;
		float orbitDegPerSec = 12.0f;
	};
	// a perfect dodge: a small push in while the slow motion lasts
	struct DodgeZoom
	{
		float inSeconds = 0.12f;
		float outSeconds = 0.35f;
		float amount = 0.2f;               // m closer at full
		float minDistance = 0.1f;          // never closer than this to the pivot
	};
	// the noise of every Shake() the Director plays (its length and strength come with each call)
	struct ShakeNoise
	{
		float frequency = 12.0f;
		int octaves = 2;
	};
	// the sideways kick spring of the player's punches (its size comes with each call)
	struct SideKick
	{
		float frequencyHz = 7.0f;
		float damping = 0.35f;             // 0 = bounces forever, 1 = no bounce
	};

	// two-target framing: one key per fighter gap; between keys the values are blended, outside they hold.
	struct FramingKey
	{
		float gap = 0.0f;       // m, player feet -> enemy feet on the ground
		float back = 0.0f;      // m behind the player
		float up = 0.0f;        // m above the player's feet
		float side = 0.0f;      // m to the player's right (+ = right shoulder)
		float lookShare = 0.0f; // 0..1 of the enemy's height: the point the pitch aims at
	};
	struct Framing
	{
		std::vector<FramingKey> keys{ { 2.0f, 3.0f, 2.4f, 0.75f, 0.5f }, { 4.5f, 2.4f, 2.0f, 0.65f, 0.42f }, { 9.0f, 1.8f, 1.6f, 0.55f, 0.38f } }; // gap ascending
		// 0..1 of the screen height the whole enemy may take at most: a bigger enemy pushes the camera back
		float enemyFitShare = 0.6f;
	};
	// A composer, on the screen's x (-1 = left edge, +1 = right edge). Zone sizes are half-widths around centerX.
	struct Composer
	{
		float centerX = 0.375f;           // where the enemy rests (lock-on starts with it here)
		float deadZone = 0.08f;           // inside: the camera does not turn
		float softZone = 0.4f;            // inside: turns back toward the dead zone, faster the further out
		float hardLimit = 0.6f;           // never further out than this (the enemy never leaves the screen)
		float softTurnDegPerSec = 300.0f; // turn speed at the soft zone's edge (0 at the dead zone's edge)
		float fastTurnDegPerSec = 600.0f; // turn speed outside the soft zone
		// the composed yaw never turns further than this from the player -> enemy axis (the move basis): at close range
		// the zones alone let the view swing far round, and then the screen no longer matches where W walks
		float maxAxisDriftDeg = 30.0f;
	};
	// The lock-on rig's own springs (critically damped): seconds to about catch up, 0 = rigid
	struct Springs
	{
		float anchorSeconds = 0.1f;  // the player point the camera orbits (a short one: he never drifts far off)
		float framingSeconds = 0.2f; // back / up / side / look height when the gap changes (no snap)
		float pitchSeconds = 0.12f;  // the pitch toward the enemy's look height (a hop or a slam doesn't jerk it)
	};
	// the slight always-on handheld drift (lock-on only), a small turn of the view, never a move of the shot
	struct Drift
	{
		float yawDeg = 0.35f;       // at most, either way
		float pitchDeg = 0.25f;
		float frequencyHz = 0.35f;  // the noise's base speed
		int octaves = 2;
		float fadeSeconds = 0.5f;   // in / out when lock-on starts / ends (no pop)
	};
	// a named kick = a damped spring pushed once (one swing out, a small bounce). Offsets are the first swing's
	// peak in the camera's own axes; right / up move the whole view, forward moves only the eye (a punch in / out).
	struct Kick
	{
		std::string id;          // what the Director's camera.Kick names (stable)
		std::string name;        // for people
		float right = 0.0f;      // m
		float up = 0.0f;         // m
		float forward = 0.0f;    // m, + = toward what it looks at
		float frequencyHz = 5.0f;
		float damping = 0.5f;    // 0 < .. < 1: lower bounces more
	};

	// a framing profile: offsets on the lock-on framing while the Director's camera.Frame(id) plays it, faded in, held,
	// faded out (real seconds). The rig's framing springs ease the sum again, so a profile starting or ending never snaps.
	struct FramingProfile
	{
		std::string id;           // what camera.Frame names (stable)
		std::string name;         // for people
		float back = 0.0f;        // m added to how far behind the player the camera sits (- = push in)
		float up = 0.0f;          // m added to how high it sits
		float lookUp = 0.0f;      // m added to the height on the enemy the pitch aims at
		float limbShare = 0.0f;   // 0..1: the point the shot composes on leans this share from the enemy to its open attack box
		float inSeconds = 0.3f;
		float holdSeconds = 0.0f; // at most: the next camera.Frame lets it go earlier
		float outSeconds = 0.5f;
	};
	// the closest / lowest a profile may bring the framing (the framing keys' own lower limits): never into the player
	static constexpr float kMinBack = 0.3f;
	static constexpr float kMinUp = 0.0f;

	View view;
	FreeOrbit freeOrbit;
	FollowDamping followDamping;
	Collision collision;
	OcclusionFade occlusionFade;
	CounterImpact counterImpact;
	CounterShot counterShot;
	EventFocus eventFocus;
	DodgeZoom dodgeZoom;
	ShakeNoise shake;
	SideKick sideKick;
	Framing framing;
	Composer composer;
	Springs springs;
	Drift drift;
	std::vector<Kick> kicks;                     // the file's list (none in code: the Director refuses a cue naming a missing one)
	std::vector<FramingProfile> framingProfiles; // as kicks
	bool loaded = false; // false = never loaded: lock-on is a plain follow camera on the enemy axis, no kicks, no drift

	// a file that can't be read at all (missing, not JSON) changes nothing: a reload keeps the last good values, so a
	// typo while tuning never swaps the camera under the player
	bool Load(const std::string& path);
	void Read(DataReader& file) override;
	const Kick* FindKick(const std::string& id) const;
	const FramingProfile* FindFramingProfile(const std::string& id) const;
};
