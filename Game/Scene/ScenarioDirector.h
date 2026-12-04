#pragma once
#include "../../Engine/Component/HitData.h"
#include "../Actor/Runtime/Event.h"
#include "HitVfxTuning.h"
#include "HitSparks.h"
#include "ScreenFx.h"
#include "SlowWindow.h"
#include "StatusResolver.h"
#include <string>
#include <utility>
#include <vector>

class BodyAura;
class CutscenePlayer;
class MainCamera;
class ParticleSystem;
class VfxLibrary;

// The Scenario Director (D-02, D-07): the last step of the frame flow. It gets this tick's HitResults + the Status
// resolver's verdict (context) and reads its inbox (events actors posted), and plays CUES. Its cases are DATA:
// Game/Assets/Tuning/director.json, a cue table
//     when { hitType, attackTag, victimState, victimActor, victimEffects, verdict }  or  when { event }   ->   do [ actions ]
// (a hit row without hitType matches any hit type). The first matching row wins (file order); a row marked
// "also": true plays on top of whichever row wins and never stops the search, so one condition (the player lost HP)
// can add an action without copying the rows it rides on. No presentation number is a C++ member.
// It TELLS, it never puppeteers. Every action is a synchronous call on a receiver whose body decides how:
//   camera.*  (MainCamera)   sparks.* (HitSparks)   vfx.* (VfxLibrary)   sound.Play   motion.* (the body's HitMotion)
//   screenFx.* (ScreenFx: the player's screen; a profile plays for this cue's slow-mo window or until Stop)
//   aura.Follow (BodyAura: the event source's body shows a profile at the level the event carries, 0 = off)
//   vfx.PlayAtSource (an effect at the event source's feet + offsetY); time.HitStop also plays on event rows (the
//   source + the event's other side, or the source's lock-on target)
// An event row may also ask for the event's number: when { event, value } (an effect's announce: its stacks now),
// or its name: when { event, name } ("attack_pattern3.slam"; a trailing * matches every name it starts with).
// Row order matters there too: "rage_over" (value 0) sits above "rage_aura" (any value), or the general row
// would win the end of the mode and the screen edge would never stop.
//   time.HitStop / sequence.* go through RequestTimeScale / RequestHitStop: the ONE place time is asked for, so S3b
//   swaps GameTime's implementation without touching a cue.
// Replaces ScenarioResolver (S2a).
class ScenarioDirector
{
public:
	bool Load(const std::string& path); // false = refused with every problem listed; it then plays nothing
	bool Save(const std::string& path) const;
	void SetCamera(MainCamera* camera) { m_camera = camera; }
	void SetParticles(ParticleSystem* particles) { m_sparks.SetParticles(particles); }
	void SetVfx(VfxLibrary* vfx, const HitVfxTuning* tuning) { m_vfx = vfx; m_tune = tuning; }
	void SetScreenFx(ScreenFx* screen) { m_screen = screen; } // before Load: the loader checks the profile names
	void SetAura(BodyAura* aura) { m_aura = aura; }           // before Load: the loader checks the profile names
	void SetCutscenes(CutscenePlayer* cutscenes) { m_cutscenes = cutscenes; } // before Load: the loader checks the names
	// before Load: every (event id, name) actors can post; a row's when.name must match one of its event's names
	void SetEventNames(std::vector<std::pair<std::string, std::string>> names) { m_eventNames = std::move(names); }
	// before Load: sources whose data was refused (an enemy attack's timeline file). A row naming "<source>" or
	// "<source>.<hit>" can never play this run; it is skipped with one log line instead of refusing every cue.
	void SetRefusedSources(std::vector<std::string> sources) { m_refusedSources = std::move(sources); }

	EventBoard& Inbox() { return m_inbox; } // actors post here (D-08)
	// once per tick, after the Status resolver: the hit cues, then the inbox (events posted earlier this tick)
	void Resolve(const std::vector<HitResult>& hits, const std::vector<StatusResult>& verdict);
	void Update(float realDeltaTime); // the running sequences (counter, perfect dodge), every tick
	void Reset();
	void DrawTuningUI();
	// after the fight tuning is reloaded: the cues whose screen profile is no longer there (empty = all fine)
	std::vector<std::string> MissingScreenProfiles() const;

private:
	struct DirectorAction
	{
		std::string name;
		std::vector<std::pair<std::string, float>> numbers;
		std::vector<std::pair<std::string, std::string>> texts;
		float Num(const char* key) const;
		const std::string& Text(const char* key) const;
	};
	struct Cue
	{
		std::string id, name;
		HitType hitType = HitType::None; // None + event set = an inbox cue
		std::string attackTag;           // "" = any, "player.*" = prefix
		std::string victimState;         // "" = any
		std::string victimActor;         // "" = any; else the victim body's actor file id ("player")
		std::vector<std::string> victimEffects; // effect tags the victim must have
		std::string verdict;             // "" / died / staggerBroke / flinched / hpLost
		std::string event;               // inbox event id
		std::string eventName;           // event rows: "" = any, else the event's name (a trailing * = prefix)
		bool hasValue = false;           // event rows: only when the event's payload value is `value`
		float value = 0.0f;
		std::vector<DirectorAction> actions;
		bool also = false;               // plays on top of the row that decides (never decides, never blocks)
	};
	struct Context
	{
		GameObject* attacker = nullptr;
		GameObject* victim = nullptr;
		const Event* event = nullptr;
		int hitStopFrames = 0; // what this cue's time.HitStop asked for: the pushback and the counter wait it out
		// the hit's own push direction (the victim read it: where the attacker stood, the attack's side); zero = none
		DirectX::XMFLOAT3 hitDirection{};
		// the slow-mo this cue's sequence.* started (real seconds from now): screenFx.Play "slowMotion" plays for it
		bool hasSlowWindow = false;
		SlowWindow slowWindow;
	};

	bool Matches(const Cue& cue, const HitResult& hit, const StatusResult* verdict) const;
	void Play(const Cue& cue, Context& ctx);
	void PlayAction(const DirectorAction& action, Context& ctx);
	DirectX::XMFLOAT3 ContactPoint(GameObject* attacker, GameObject* victim) const;
	// a hit-weight row's effect (vfx.PlayHit's flash or vfx.PlaySplash's spray) exists; a name with no file is logged once
	bool HasWeightEffect(const std::string& effect) const;
	// vfx.PlaySplash: the flat attacker -> victim direction tipped by the striking limb's side and upward
	DirectX::XMFLOAT3 SplashDirection(DirectX::XMFLOAT3 flat, const GameObject* attacker, float swingDegrees, float liftDegrees) const;
	// D-94: the spray bent toward the picture's plane (0 = as in the world, 1 = fully across the screen), so it reads
	// sideways like the reference even when the hit runs into the screen (the over-the-shoulder camera)
	DirectX::XMFLOAT3 TowardScreenPlane(DirectX::XMFLOAT3 dir, float amount) const;
	static constexpr float kSplashSwingMaxDeg = 80.0f; // vfx.PlaySplash's turn limits (load refuses past them)
	static constexpr float kSplashLiftMaxDeg = 80.0f;
	static constexpr float kScreenPlaneMinSq = 0.01f; // on-screen part under ~0.1 of the direction: treated as none

	// the one way time is asked for: GameTime's one curve, and the owners (actor bodies) taken off it for now,
	// who keep 1x (Fury: the world slow, the player normal). Empty = everyone on the curve.
	void RequestTimeScale(float scale, const std::vector<const void*>& offCurve = {});
	void RequestHitStop(GameObject* who, int frames);

	void StartCounter(Context& ctx, const DirectorAction& action);
	void StartPerfectDodge(Context& ctx);
	float ScaleFor(const SlowWindow& window, float t) const; // the time scale a slow-mo window asks for at t

	struct Slow { float scale = 1.0f; float seconds = 0.0f; float releaseSeconds = 0.0f; };
	struct Contact { float along = 0.0f; float height = 0.0f; };
	struct CounterRun
	{
		bool active = false;
		float time = 0.0f;  // real seconds since the hit
		float impactSeconds = 0.0f;
		GameObject* attacker = nullptr;
		GameObject* victim = nullptr;
		DirectX::XMFLOAT3 knockbackDir{};
		float knockbackDistance = 0.0f;
		float knockbackSeconds = 0.0f;
		bool knockbackTold = false;
		SlowWindow window;  // impact (1x) -> slow -> release: the time it asks for, and what the screen shows
	};
	struct DodgeRun { bool active = false; float time = 0.0f; SlowWindow window; };
	// time.WorldSlow .. time.WorldNormal (a Fury): the world at scale, `keep` (the one in Fury) at 1x
	struct WorldSlow { bool active = false; float scale = 1.0f; const void* keep = nullptr; };

	bool m_loaded = false;
	std::vector<Cue> m_cues;
	Slow m_slow;
	Contact m_contact;
	CounterRun m_counter;
	DodgeRun m_dodge;
	WorldSlow m_worldSlow;
	EventBoard m_inbox;
	MainCamera* m_camera = nullptr;
	HitSparks m_sparks;
	VfxLibrary* m_vfx = nullptr;
	const HitVfxTuning* m_tune = nullptr;
	ScreenFx* m_screen = nullptr;
	BodyAura* m_aura = nullptr;
	CutscenePlayer* m_cutscenes = nullptr;
	std::vector<std::pair<std::string, std::string>> m_eventNames;
	std::vector<std::string> m_refusedSources;
	std::string m_path;
	std::string m_fileStatus;
};
