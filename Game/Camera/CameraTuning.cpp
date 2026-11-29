#include "CameraTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <sstream>

using nlohmann::json;

namespace
{
	std::string Fmt(float x) { char b[32]; snprintf(b, sizeof(b), "%g", x); return b; }

	// every key known, present, a number in its range; problems are collected, never fixed silently (Q-13)
	struct Reader
	{
		std::vector<std::string>& problems;
		void Keys(const json& o, const std::string& where, std::initializer_list<const char*> known)
		{
			if (!o.is_object()) { problems.push_back(where + " must be an object"); return; }
			for (auto it = o.begin(); it != o.end(); ++it)
			{
				bool ok = false;
				for (const char* k : known) ok |= it.key() == k;
				if (!ok) problems.push_back(where + ": unknown key \"" + it.key() + "\"");
			}
		}
		const json& Object(const json& o, const char* key, const std::string& where)
		{
			static const json empty = json::object();
			auto it = o.is_object() ? o.find(key) : o.end();
			if (!o.is_object() || it == o.end() || !it->is_object()) { problems.push_back(where + ": \"" + key + "\" must be an object"); return empty; }
			return *it;
		}
		void Num(const json& o, const char* key, float& out, float lo, float hi, const std::string& where)
		{
			auto it = o.is_object() ? o.find(key) : o.end();
			if (!o.is_object() || it == o.end()) { problems.push_back(where + ": \"" + key + "\" is missing"); return; }
			if (!it->is_number()) { problems.push_back(where + "." + key + " must be a number"); return; }
			const float x = it->get<float>();
			if (!(x >= lo && x <= hi)) { problems.push_back(where + "." + key + " = " + it->dump() + " is outside " + Fmt(lo) + " .. " + Fmt(hi)); return; }
			out = x;
		}
		void Int(const json& o, const char* key, int& out, int lo, int hi, const std::string& where)
		{
			float x = (float)out;
			Num(o, key, x, (float)lo, (float)hi, where);
			if (x != (float)(int)x) { problems.push_back(where + "." + key + " must be a whole number"); return; }
			out = (int)x;
		}
		void Text(const json& o, const char* key, std::string& out, const std::string& where)
		{
			auto it = o.is_object() ? o.find(key) : o.end();
			if (!o.is_object() || it == o.end() || !it->is_string() || it->get<std::string>().empty()) { problems.push_back(where + ": \"" + key + "\" must be text"); return; }
			out = it->get<std::string>();
		}
	};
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
	std::vector<std::string> problems;
	json root;
	{
		std::ifstream f(path, std::ios::binary);
		if (!f) problems.push_back("cannot open the file");
		else
		{
			std::stringstream ss;
			ss << f.rdbuf();
			root = json::parse(ss.str(), nullptr, false);
			if (root.is_discarded() || !root.is_object()) problems.push_back("not a valid JSON object");
		}
	}
	CameraTuning t;
	if (problems.empty())
	{
		Reader r{ problems };
		r.Keys(root, "file", { "version", "clock", "lockOn", "drift", "kicks", "framingProfiles" });
		// typed checks, not json::value(): a wrong-typed value is a listed problem, never an exception
		auto version = root.find("version");
		if (version == root.end() || !version->is_number_integer() || version->get<int>() != 1) problems.push_back("file: \"version\" must be 1");
		// the one clock this file can name: the camera is updated with real time (DemoScene), so a world-clock kick
		// would need a different update, not a different number
		auto clock = root.find("clock");
		if (clock == root.end() || !clock->is_string() || clock->get<std::string>() != "real") problems.push_back("file: \"clock\" must be \"real\" (every second / Hz here is real time)");

		const json& lock = r.Object(root, "lockOn", "file");
		r.Keys(lock, "lockOn", { "framing", "composer", "springs" });
		const json& sp = r.Object(lock, "springs", "lockOn");
		r.Keys(sp, "lockOn.springs", { "anchorSeconds", "framingSeconds", "pitchSeconds" });
		r.Num(sp, "anchorSeconds", t.springs.anchorSeconds, 0.0f, 2.0f, "lockOn.springs");
		r.Num(sp, "framingSeconds", t.springs.framingSeconds, 0.0f, 2.0f, "lockOn.springs");
		r.Num(sp, "pitchSeconds", t.springs.pitchSeconds, 0.0f, 2.0f, "lockOn.springs");
		const json& fr = r.Object(lock, "framing", "lockOn");
		r.Keys(fr, "lockOn.framing", { "keys", "enemyFitShare" });
		r.Num(fr, "enemyFitShare", t.framing.enemyFitShare, 0.1f, 1.0f, "lockOn.framing");
		auto keys = fr.find("keys");
		if (keys == fr.end() || !keys->is_array() || keys->empty()) problems.push_back("lockOn.framing: \"keys\" must be a list of at least one key");
		else
			for (size_t i = 0; i < keys->size(); ++i)
			{
				const std::string where = "lockOn.framing.keys[" + std::to_string(i) + "]";
				const json& kj = (*keys)[i];
				r.Keys(kj, where, { "gap", "back", "up", "side", "lookShare" });
				FramingKey k;
				r.Num(kj, "gap", k.gap, 0.0f, 50.0f, where);
				r.Num(kj, "back", k.back, kMinBack, 15.0f, where);
				r.Num(kj, "up", k.up, kMinUp, 10.0f, where);
				r.Num(kj, "side", k.side, -3.0f, 3.0f, where);
				r.Num(kj, "lookShare", k.lookShare, 0.0f, 1.0f, where);
				if (!t.framing.keys.empty() && k.gap <= t.framing.keys.back().gap) problems.push_back(where + ".gap must be larger than the key before it");
				t.framing.keys.push_back(k);
			}

		const json& c = r.Object(lock, "composer", "lockOn");
		r.Keys(c, "lockOn.composer", { "centerX", "deadZone", "softZone", "hardLimit", "softTurnDegPerSec", "fastTurnDegPerSec", "maxAxisDriftDeg" });
		r.Num(c, "centerX", t.composer.centerX, -0.5f, 0.5f, "lockOn.composer");
		r.Num(c, "deadZone", t.composer.deadZone, 0.0f, 0.9f, "lockOn.composer");
		r.Num(c, "softZone", t.composer.softZone, 0.0f, 0.95f, "lockOn.composer");
		r.Num(c, "hardLimit", t.composer.hardLimit, 0.05f, 0.95f, "lockOn.composer");
		r.Num(c, "softTurnDegPerSec", t.composer.softTurnDegPerSec, 0.0f, 2000.0f, "lockOn.composer");
		r.Num(c, "fastTurnDegPerSec", t.composer.fastTurnDegPerSec, 0.0f, 5000.0f, "lockOn.composer");
		r.Num(c, "maxAxisDriftDeg", t.composer.maxAxisDriftDeg, 0.0f, 180.0f, "lockOn.composer");
		const Composer& cm = t.composer;
		if (!(cm.deadZone < cm.softZone && cm.softZone <= cm.hardLimit)) problems.push_back("lockOn.composer: needs deadZone < softZone <= hardLimit");
		if (std::fabs(cm.centerX) + cm.hardLimit > 0.98f) problems.push_back("lockOn.composer: |centerX| + hardLimit must stay inside the screen (<= 0.98)");

		const json& d = r.Object(root, "drift", "file");
		r.Keys(d, "drift", { "yawDeg", "pitchDeg", "frequencyHz", "octaves", "fadeSeconds" });
		r.Num(d, "yawDeg", t.drift.yawDeg, 0.0f, 5.0f, "drift");
		r.Num(d, "pitchDeg", t.drift.pitchDeg, 0.0f, 5.0f, "drift");
		r.Num(d, "frequencyHz", t.drift.frequencyHz, 0.01f, 5.0f, "drift");
		r.Int(d, "octaves", t.drift.octaves, 1, 6, "drift");
		r.Num(d, "fadeSeconds", t.drift.fadeSeconds, 0.01f, 5.0f, "drift");

		auto kicks = root.find("kicks");
		if (kicks == root.end() || !kicks->is_array()) problems.push_back("file: \"kicks\" must be a list");
		else
			for (size_t i = 0; i < kicks->size(); ++i)
			{
				const json& kj = (*kicks)[i];
				Kick k;
				std::string where = "kicks[" + std::to_string(i) + "]";
				r.Keys(kj, where, { "id", "name", "right", "up", "forward", "frequencyHz", "damping" });
				r.Text(kj, "id", k.id, where);
				r.Text(kj, "name", k.name, where);
				where += " (" + k.id + ")";
				for (const Kick& other : t.kicks) if (!k.id.empty() && other.id == k.id) problems.push_back(where + ": the id is used twice");
				r.Num(kj, "right", k.right, -1.0f, 1.0f, where);
				r.Num(kj, "up", k.up, -1.0f, 1.0f, where);
				r.Num(kj, "forward", k.forward, -1.0f, 1.0f, where);
				r.Num(kj, "frequencyHz", k.frequencyHz, 0.5f, 30.0f, where);
				r.Num(kj, "damping", k.damping, 0.05f, 0.95f, where); // the peak formula needs 0 < damping < 1
				t.kicks.push_back(k);
			}

		auto profiles = root.find("framingProfiles");
		if (profiles == root.end() || !profiles->is_array()) problems.push_back("file: \"framingProfiles\" must be a list");
		else
			for (size_t i = 0; i < profiles->size(); ++i)
			{
				const json& pj = (*profiles)[i];
				FramingProfile p;
				std::string where = "framingProfiles[" + std::to_string(i) + "]";
				r.Keys(pj, where, { "id", "name", "back", "up", "lookUp", "limbShare", "inSeconds", "holdSeconds", "outSeconds" });
				r.Text(pj, "id", p.id, where);
				r.Text(pj, "name", p.name, where);
				where += " (" + p.id + ")";
				for (const FramingProfile& other : t.framingProfiles) if (!p.id.empty() && other.id == p.id) problems.push_back(where + ": the id is used twice");
				r.Num(pj, "back", p.back, -3.0f, 5.0f, where);
				r.Num(pj, "up", p.up, -2.0f, 4.0f, where);
				r.Num(pj, "lookUp", p.lookUp, -2.0f, 4.0f, where);
				r.Num(pj, "limbShare", p.limbShare, 0.0f, 1.0f, where);
				r.Num(pj, "inSeconds", p.inSeconds, 0.01f, 3.0f, where);
				r.Num(pj, "holdSeconds", p.holdSeconds, 0.0f, 5.0f, where);
				r.Num(pj, "outSeconds", p.outSeconds, 0.01f, 3.0f, where);
				t.framingProfiles.push_back(p);
			}
	}

	if (!problems.empty())
	{
		std::wstring msg = L"CAMERA REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			(loaded ? L" problems): nothing of it is used, the last good camera.json stays:\n"
			        : L" problems): nothing of it is used; lock-on is a plain follow camera on the enemy axis, no kicks, no drift:\n");
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	*this = std::move(t);
	loaded = true;
	Debug::Log(L"Camera: " + std::to_wstring(kicks.size()) + L" kicks from " + Debug::ToWideString(path.c_str()) + L"\n");
	Debug::Log(L"Camera: " + std::to_wstring(framingProfiles.size()) + L" framing profiles\n");
	return true;
}
