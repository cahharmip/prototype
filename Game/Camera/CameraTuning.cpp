#include "CameraTuning.h"
#include "../../Engine/pch.h"
#include "../Data/DataFile.h"
#include "../Data/DataReader.h"
#include <cmath>

namespace
{
	constexpr int kVersion = 1;

	void ReadView(DataReader& section, CameraTuning::View& view)
	{
		section.Number("fovDeg", view.fovDeg, 30.0f, 120.0f);
		section.Number("startPitchDeg", view.startPitchDeg, -89.0f, 89.0f);
		section.Number("enterBlendSeconds", view.enterBlendSeconds, 0.01f, 1.0f);
	}

	void ReadFreeOrbit(DataReader& section, CameraTuning::FreeOrbit& orbit)
	{
		const CameraTuning::FreeOrbit shipped;
		section.Number("mouseDegPerCount", orbit.mouseDegPerCount, 0.01f, 1.0f);
		section.Number("padDegPerSec", orbit.padDegPerSec, 30.0f, 400.0f);
		section.Number("distance", orbit.distance, 0.5f, 15.0f);
		section.Number("pivotHeight", orbit.pivotHeight, 0.0f, 3.0f);
		section.Number("maxPitchDeg", orbit.maxPitchDeg, -89.0f, 89.0f);
		section.Number("minPitchDeg", orbit.minPitchDeg, -89.0f, 89.0f);
		if (orbit.minPitchDeg >= orbit.maxPitchDeg)
		{
			section.Problems().Warn(section.Where() + ": minPitchDeg must be below maxPitchDeg: the shipped pitch limits are used");
			orbit.minPitchDeg = shipped.minPitchDeg;
			orbit.maxPitchDeg = shipped.maxPitchDeg;
		}
	}

	void ReadFollowDamping(DataReader& section, CameraTuning::FollowDamping& damping)
	{
		section.Number("pivotGroundSeconds", damping.pivotGroundSeconds, 0.0f, 1.0f);
		section.Number("pivotHeightSeconds", damping.pivotHeightSeconds, 0.0f, 1.0f);
		section.Number("angleSeconds", damping.angleSeconds, 0.0f, 0.5f);
		section.Number("distanceSeconds", damping.distanceSeconds, 0.0f, 1.0f);
	}

	void ReadCollision(DataReader& section, CameraTuning::Collision& collision)
	{
		section.Flag("enabled", collision.enabled);
		section.Number("probeRadius", collision.probeRadius, 0.18f, 0.6f); // below 0.18 the near plane's corners clip
		section.Number("chestHeight", collision.chestHeight, 0.3f, 2.0f);
		section.Number("growBackSeconds", collision.growBackSeconds, 0.0f, 1.5f);
		section.Flag("enemyBlocks", collision.enemyBlocks);
		section.Number("rootJumpReset", collision.rootJumpReset, 0.05f, 3.0f);
	}

	void ReadOcclusionFade(DataReader& section, CameraTuning::OcclusionFade& fade)
	{
		section.Number("goneAt", fade.goneAt, 0.0f, 1.0f);
		section.Number("solidFrom", fade.solidFrom, 0.05f, 2.0f);
		if (fade.solidFrom <= fade.goneAt) section.Problems().Warn(section.Where() + ": solidFrom should be above goneAt (the fade becomes a cut)");
	}

	void ReadCounter(DataReader& section, CameraTuning::CounterImpact& impact, CameraTuning::CounterShot& shot)
	{
		DataReader impactSection = section.Child("impact");
		impactSection.Number("shakeSeconds", impact.shakeSeconds, 0.0f, 1.0f);
		impactSection.Number("shakeAmplitude", impact.shakeAmplitude, 0.0f, 2.0f);
		impactSection.Number("shakeFrequency", impact.shakeFrequency, 1.0f, 40.0f);
		impactSection.Whole("shakeOctaves", impact.shakeOctaves, 1, 6);
		impactSection.Number("zoomSeconds", impact.zoomSeconds, 0.0f, 1.0f);
		impactSection.Number("zoomAmount", impact.zoomAmount, 0.0f, 3.0f);
		impactSection.Number("yawDeg", impact.yawDeg, -45.0f, 45.0f);
		DataReader shotSection = section.Child("shot");
		shotSection.Number("yawOffsetDeg", shot.yawOffsetDeg, 0.0f, 180.0f);
		shotSection.Number("pitchDeg", shot.pitchDeg, -30.0f, 30.0f);
		shotSection.Number("distance", shot.distance, 1.0f, 10.0f);
		shotSection.Number("height", shot.height, 0.0f, 3.0f);
		shotSection.Number("blendInSeconds", shot.blendInSeconds, 0.01f, 1.0f);
		shotSection.Number("blendOutSeconds", shot.blendOutSeconds, 0.01f, 1.5f);
	}

	void ReadEventFocus(DataReader& section, CameraTuning::EventFocus& focus)
	{
		section.Number("distance", focus.distance, 1.0f, 20.0f);
		section.Number("blendSeconds", focus.blendSeconds, 0.01f, 3.0f);
		section.Number("height", focus.height, 0.0f, 5.0f);
		section.Number("pitchDeg", focus.pitchDeg, -30.0f, 60.0f);
		section.Number("orbitDegPerSec", focus.orbitDegPerSec, -90.0f, 90.0f);
	}

	void ReadDodgeZoom(DataReader& section, CameraTuning::DodgeZoom& zoom)
	{
		section.Number("inSeconds", zoom.inSeconds, 0.01f, 0.5f);
		section.Number("outSeconds", zoom.outSeconds, 0.01f, 1.0f);
		section.Number("amount", zoom.amount, 0.0f, 3.0f);
		section.Number("minDistance", zoom.minDistance, 0.05f, 3.0f);
	}

	void ReadLockOn(DataReader& section, CameraTuning& tuning)
	{
		DataReader springs = section.Child("springs");
		springs.Number("anchorSeconds", tuning.springs.anchorSeconds, 0.0f, 2.0f);
		springs.Number("framingSeconds", tuning.springs.framingSeconds, 0.0f, 2.0f);
		springs.Number("pitchSeconds", tuning.springs.pitchSeconds, 0.0f, 2.0f);

		DataReader framing = section.Child("framing");
		framing.Number("enemyFitShare", tuning.framing.enemyFitShare, 0.1f, 1.0f);
		if (framing.Has("keys"))
		{
			std::vector<CameraTuning::FramingKey> keys;
			for (DataReader& item : framing.Items("keys"))
			{
				CameraTuning::FramingKey key;
				item.Number("gap", key.gap, 0.0f, 50.0f);
				item.Number("back", key.back, CameraTuning::kMinBack, 15.0f);
				item.Number("up", key.up, CameraTuning::kMinUp, 10.0f);
				item.Number("side", key.side, -3.0f, 3.0f);
				item.Number("lookShare", key.lookShare, 0.0f, 1.0f);
				keys.push_back(key);
			}
			bool isAscending = !keys.empty();
			for (size_t i = 1; i < keys.size(); ++i) isAscending &= keys[i].gap > keys[i - 1].gap;
			// the framing blends between neighbouring keys: a list it can't walk keeps the shipped keys
			if (isAscending) tuning.framing.keys = keys;
			else framing.Problems().Warn(framing.Where() + ".keys must be at least one key, each gap larger than the one before: the shipped keys are used");
		}

		DataReader composer = section.Child("composer");
		CameraTuning::Composer read = tuning.composer;
		composer.Number("centerX", read.centerX, -0.5f, 0.5f);
		composer.Number("deadZone", read.deadZone, 0.0f, 0.9f);
		composer.Number("softZone", read.softZone, 0.0f, 0.95f);
		composer.Number("hardLimit", read.hardLimit, 0.05f, 0.95f);
		composer.Number("softTurnDegPerSec", read.softTurnDegPerSec, 0.0f, 2000.0f);
		composer.Number("fastTurnDegPerSec", read.fastTurnDegPerSec, 0.0f, 5000.0f);
		composer.Number("maxAxisDriftDeg", read.maxAxisDriftDeg, 0.0f, 180.0f);
		// the zones nest and stay on the screen, or the composer has no rest position to turn back to
		if (!(read.deadZone < read.softZone && read.softZone <= read.hardLimit))
			composer.Problems().Warn(composer.Where() + ": needs deadZone < softZone <= hardLimit: the shipped composer is used");
		else if (std::fabs(read.centerX) + read.hardLimit > 0.98f)
			composer.Problems().Warn(composer.Where() + ": |centerX| + hardLimit must stay inside the screen (<= 0.98): the shipped composer is used");
		else tuning.composer = read;
	}

	void ReadDrift(DataReader& section, CameraTuning::Drift& drift)
	{
		section.Number("yawDeg", drift.yawDeg, 0.0f, 5.0f);
		section.Number("pitchDeg", drift.pitchDeg, 0.0f, 5.0f);
		section.Number("frequencyHz", drift.frequencyHz, 0.01f, 5.0f);
		section.Whole("octaves", drift.octaves, 1, 6);
		section.Number("fadeSeconds", drift.fadeSeconds, 0.01f, 5.0f);
	}

	// an item without an id can't be named by the Director, and a second item with the same id would never play
	bool TakeId(DataReader& item, std::string& id, const std::vector<std::string>& taken)
	{
		item.Text("id", id);
		if (id.empty()) { item.Problems().Warn(item.Where() + ": has no \"id\": left out"); return false; }
		for (const std::string& other : taken)
			if (other == id) { item.Problems().Warn(item.Where() + ": the id \"" + id + "\" is used twice: the second is left out"); return false; }
		return true;
	}

	void ReadKicks(DataReader& file, std::vector<CameraTuning::Kick>& kicks)
	{
		std::vector<std::string> ids;
		for (DataReader& item : file.Items("kicks"))
		{
			CameraTuning::Kick kick;
			if (!TakeId(item, kick.id, ids)) continue;
			item.Text("name", kick.name);
			item.Number("right", kick.right, -1.0f, 1.0f);
			item.Number("up", kick.up, -1.0f, 1.0f);
			item.Number("forward", kick.forward, -1.0f, 1.0f);
			item.Number("frequencyHz", kick.frequencyHz, 0.5f, 30.0f);
			item.Number("damping", kick.damping, 0.05f, 0.95f); // the first swing's formula needs 0 < damping < 1
			ids.push_back(kick.id);
			kicks.push_back(kick);
		}
	}

	void ReadFramingProfiles(DataReader& file, std::vector<CameraTuning::FramingProfile>& profiles)
	{
		std::vector<std::string> ids;
		for (DataReader& item : file.Items("framingProfiles"))
		{
			CameraTuning::FramingProfile profile;
			if (!TakeId(item, profile.id, ids)) continue;
			item.Text("name", profile.name);
			item.Number("back", profile.back, -3.0f, 5.0f);
			item.Number("up", profile.up, -2.0f, 4.0f);
			item.Number("lookUp", profile.lookUp, -2.0f, 4.0f);
			item.Number("limbShare", profile.limbShare, 0.0f, 1.0f);
			item.Number("inSeconds", profile.inSeconds, 0.01f, 3.0f);
			item.Number("holdSeconds", profile.holdSeconds, 0.0f, 5.0f);
			item.Number("outSeconds", profile.outSeconds, 0.01f, 3.0f);
			ids.push_back(profile.id);
			profiles.push_back(profile);
		}
	}
}

void CameraTuning::Read(DataReader& file)
{
	// the camera is updated with real time (DemoScene): a world-clock file would need a different update, not a
	// different number
	std::string clock = "real";
	file.Text("clock", clock);
	if (clock != "real") file.Problems().Warn("\"clock\" = \"" + clock + "\": every second / Hz here is real time (read as \"real\")");

	DataReader viewSection = file.Child("view");
	ReadView(viewSection, view);
	DataReader freeOrbitSection = file.Child("freeOrbit");
	ReadFreeOrbit(freeOrbitSection, freeOrbit);
	DataReader followSection = file.Child("followDamping");
	ReadFollowDamping(followSection, followDamping);
	DataReader collisionSection = file.Child("collision");
	ReadCollision(collisionSection, collision);
	DataReader fadeSection = file.Child("occlusionFade");
	ReadOcclusionFade(fadeSection, occlusionFade);
	DataReader counterSection = file.Child("counter");
	ReadCounter(counterSection, counterImpact, counterShot);
	DataReader focusSection = file.Child("eventFocus");
	ReadEventFocus(focusSection, eventFocus);
	DataReader dodgeSection = file.Child("dodgeZoom");
	ReadDodgeZoom(dodgeSection, dodgeZoom);
	DataReader shakeSection = file.Child("shake");
	shakeSection.Number("frequency", shake.frequency, 1.0f, 40.0f);
	shakeSection.Whole("octaves", shake.octaves, 1, 6);
	DataReader sideKickSection = file.Child("sideKick");
	sideKickSection.Number("frequencyHz", sideKick.frequencyHz, 1.0f, 20.0f);
	sideKickSection.Number("damping", sideKick.damping, 0.05f, 1.0f);

	DataReader lockOnSection = file.Child("lockOn");
	ReadLockOn(lockOnSection, *this);
	DataReader driftSection = file.Child("drift");
	ReadDrift(driftSection, drift);
	ReadKicks(file, kicks);
	ReadFramingProfiles(file, framingProfiles);
}

const CameraTuning::Kick* CameraTuning::FindKick(const std::string& id) const
{
	for (const Kick& k : kicks) if (k.id == id) return &k;
	return nullptr;
}

const CameraTuning::FramingProfile* CameraTuning::FindFramingProfile(const std::string& id) const
{
	for (const FramingProfile& p : framingProfiles) if (p.id == id) return &p;
	return nullptr;
}

bool CameraTuning::Load(const std::string& path)
{
	// read into a fresh copy: a missing key takes the shipped default (not a value an earlier load left), and a file
	// that can't be read leaves this one as it was
	CameraTuning read;
	DataFile file("camera", kVersion);
	file.SetRootReader(&read);
	if (!file.Load(path))
	{
		Debug::Log(Debug::ToWideString(("Camera: " + path + (loaded ? " not read: the last good camera.json stays\n"
			: " not read: lock-on is a plain follow camera on the enemy axis, no kicks, no drift\n")).c_str()));
		return false;
	}
	read.loaded = true;
	*this = std::move(read);
	Debug::Log(L"Camera: " + std::to_wstring(kicks.size()) + L" kicks from " + Debug::ToWideString(path.c_str()) + L"\n");
	Debug::Log(L"Camera: " + std::to_wstring(framingProfiles.size()) + L" framing profiles\n");
	return true;
}
