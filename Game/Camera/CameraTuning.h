#pragma once
#include <string>
#include <vector>

// S9b (D-82 A + B + E): the lock-on camera's numbers, from Game/Assets/Tuning/camera.json. Every second / Hz here
// runs on REAL time (the file says "clock": "real"): the camera keeps moving through hit stop and slow motion, like
// the R10 damping it sits on.
struct CameraTuning
{
	// B two-target framing: one key per fighter gap; between keys the values are blended, outside they hold.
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
		std::vector<FramingKey> keys; // gap ascending
		// 0..1 of the screen height the whole enemy may take at most: a bigger enemy pushes the camera back
		float enemyFitShare = 0.0f;
	};
	// A composer, on the screen's x (-1 = left edge, +1 = right edge). Zone sizes are half-widths around centerX.
	struct Composer
	{
		float centerX = 0.0f;           // where the enemy rests (lock-on starts with it here)
		float deadZone = 0.0f;          // inside: the camera does not turn
		float softZone = 0.0f;          // inside: turns back toward the dead zone, faster the further out
		float hardLimit = 0.0f;         // never further out than this (the enemy never leaves the screen)
		float softTurnDegPerSec = 0.0f; // turn speed at the soft zone's edge (0 at the dead zone's edge)
		float fastTurnDegPerSec = 0.0f; // turn speed outside the soft zone
	};
	// E: the slight always-on handheld drift (lock-on only), a small turn of the view, never a move of the shot
	struct Drift
	{
		float yawDeg = 0.0f;       // at most, either way
		float pitchDeg = 0.0f;
		float frequencyHz = 0.0f;  // the noise's base speed
		int octaves = 1;
		float fadeSeconds = 0.0f;  // in / out when lock-on starts / ends (no pop)
	};
	// E: a named kick = a damped spring pushed once (one swing out, a small bounce). Offsets are the first swing's
	// peak in the camera's own axes; right / up move the whole view, forward moves only the eye (a punch in / out).
	struct Kick
	{
		std::string id;          // what the Director's camera.Kick names (stable)
		std::string name;        // for people
		float right = 0.0f;      // m
		float up = 0.0f;         // m
		float forward = 0.0f;    // m, + = toward what it looks at
		float frequencyHz = 0.0f;
		float damping = 0.0f;    // 0 < .. < 1: lower bounces more
	};

	Framing framing;
	Composer composer;
	Drift drift;
	std::vector<Kick> kicks;
	bool loaded = false; // false = refused or never read: the lock-on keeps its fixed shoulder, no kicks, no drift

	// Q-13: every problem in the file is listed in ONE log message and nothing of it is used
	bool Load(const std::string& path);
	const Kick* FindKick(const std::string& id) const;
};
