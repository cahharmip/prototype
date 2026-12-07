#pragma once
#include "../Data/ISectionReader.h"
#include <string>
#include <vector>

struct CameraTuning : public ISectionReader
{
	struct View
	{
		float fovDeg = 70.0f;
		float startPitchDeg = 15.0f;
		float enterBlendSeconds = 0.2f;
	};
	struct FreeOrbit
	{
		float mouseDegPerCount = 0.15f;
		float padDegPerSec = 150.0f;
		float distance = 3.0f;
		float pivotHeight = 1.0f;
		float maxPitchDeg = 15.0f;
		float minPitchDeg = -70.0f;
	};
	struct FollowDamping
	{
		float pivotGroundSeconds = 0.12f;
		float pivotHeightSeconds = 0.25f;
		float angleSeconds = 0.0f;
		float distanceSeconds = 0.2f;
	};
	struct Collision
	{
		bool enabled = true;
		float probeRadius = 0.25f;
		float chestHeight = 1.0f;
		float growBackSeconds = 0.35f;
		bool enemyBlocks = false;
		float rootJumpReset = 1.0f;
	};
	struct OcclusionFade
	{
		float goneAt = 0.15f;
		float solidFrom = 0.6f;
	};
	struct CounterImpact
	{
		float shakeSeconds = 0.5f;
		float shakeAmplitude = 1.0f;
		float shakeFrequency = 8.0f;
		int shakeOctaves = 2;
		float zoomSeconds = 0.6f;
		float zoomAmount = 1.2f;
		float yawDeg = 0.0f;
	};
	struct CounterShot
	{
		float yawOffsetDeg = 90.0f;
		float pitchDeg = 8.0f;
		float distance = 3.5f;
		float height = 1.0f;
		float blendInSeconds = 0.25f;
		float blendOutSeconds = 0.5f;
	};
	struct EventFocus
	{
		float distance = 5.0f;
		float blendSeconds = 0.8f;
		float height = 2.0f;
		float pitchDeg = 5.0f;
		float orbitDegPerSec = 12.0f;
	};
	struct DodgeZoom
	{
		float inSeconds = 0.12f;
		float outSeconds = 0.35f;
		float amount = 0.2f;
		float minDistance = 0.1f;
	};
	struct ShakeNoise
	{
		float frequency = 12.0f;
		int octaves = 2;
	};
	struct SideKick
	{
		float frequencyHz = 7.0f;
		float damping = 0.35f;
	};

	struct FramingKey
	{
		float gap = 0.0f;
		float back = 0.0f;
		float up = 0.0f;
		float side = 0.0f;
		float lookShare = 0.0f;
	};
	struct Framing
	{
		std::vector<FramingKey> keys{ { 2.0f, 3.0f, 2.4f, 0.75f, 0.5f }, { 4.5f, 2.4f, 2.0f, 0.65f, 0.42f }, { 9.0f, 1.8f, 1.6f, 0.55f, 0.38f } };
		float enemyFitShare = 0.6f;
	};
	struct Composer
	{
		float centerX = 0.375f;
		float deadZone = 0.08f;
		float softZone = 0.4f;
		float hardLimit = 0.6f;
		float softTurnDegPerSec = 300.0f;
		float fastTurnDegPerSec = 600.0f;
		float maxAxisDriftDeg = 30.0f;
	};
	struct Springs
	{
		float anchorSeconds = 0.1f;
		float framingSeconds = 0.2f;
		float pitchSeconds = 0.12f;
	};
	struct Drift
	{
		float yawDeg = 0.35f;
		float pitchDeg = 0.25f;
		float frequencyHz = 0.35f;
		int octaves = 2;
		float fadeSeconds = 0.5f;
	};
	struct Kick
	{
		std::string id;
		std::string name;
		float right = 0.0f;
		float up = 0.0f;
		float forward = 0.0f;
		float frequencyHz = 5.0f;
		float damping = 0.5f;
	};

	struct FramingProfile
	{
		std::string id;
		std::string name;
		float back = 0.0f;
		float up = 0.0f;
		float lookUp = 0.0f;
		float limbShare = 0.0f;
		float inSeconds = 0.3f;
		float holdSeconds = 0.0f;
		float outSeconds = 0.5f;
	};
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
	std::vector<Kick> kicks;
	std::vector<FramingProfile> framingProfiles;
	bool loaded = false;

	bool Load(const std::string& path);
	void Read(DataReader& file) override;
	const Kick* FindKick(const std::string& id) const;
	const FramingProfile* FindFramingProfile(const std::string& id) const;
};
