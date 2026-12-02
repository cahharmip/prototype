#pragma once
// Q-13 strict reading of a settings file: every key known, present, the right type and in range, or the problem is
// listed; the caller refuses the whole file with every problem in one message (never a silent default). Shared by
// the files that are read strictly (fight.json's screen sections, the .timeline files). Include only from .cpp files
// (JsonUtil.h pulls in the full nlohmann/json header).
#include "JsonUtil.h"
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace JsonStrict
{
	using nlohmann::json;

	inline std::string Fmt(float x) { char b[32]; snprintf(b, sizeof(b), "%g", x); return b; }

	struct Strict
	{
		std::vector<std::string>& problems;
		// keys this object may have; `renamed` = old key -> what to write now (said by name, never ignored)
		void Keys(const json& o, const std::string& where, std::initializer_list<const char*> known,
			std::initializer_list<std::pair<const char*, const char*>> renamed = {})
		{
			for (auto it = o.begin(); it != o.end(); ++it)
			{
				bool ok = false;
				for (const char* k : known) ok |= it.key() == k;
				if (ok) continue;
				std::string msg = where + ": unknown key \"" + it.key() + "\"";
				for (const auto& [old, now] : renamed) if (it.key() == old) msg = where + ": \"" + old + "\" was renamed: " + now;
				problems.push_back(msg);
			}
		}
		const json* Find(const json& o, const char* key, const std::string& where)
		{
			auto it = o.find(key);
			if (it == o.end()) { problems.push_back(where + ": \"" + key + "\" is missing"); return nullptr; }
			return &*it;
		}
		void Num(const json& o, const char* key, float& out, float lo, float hi, const std::string& where, bool whole = false)
		{
			const json* v = Find(o, key, where);
			if (v == nullptr) return;
			if (!v->is_number()) { problems.push_back(where + "." + key + " must be a number"); return; }
			const float x = v->get<float>();
			if (!(x >= lo && x <= hi)) { problems.push_back(where + "." + key + " = " + v->dump() + " is outside " + Fmt(lo) + " .. " + Fmt(hi)); return; }
			if (whole && x != std::floor(x)) { problems.push_back(where + "." + key + " = " + v->dump() + " must be a whole number"); return; }
			out = x;
		}
		void Int(const json& o, const char* key, int& out, int lo, int hi, const std::string& where)
		{
			float x = (float)out;
			Num(o, key, x, (float)lo, (float)hi, where, true);
			out = (int)x;
		}
		void Color(const json& o, const char* key, DirectX::XMFLOAT3& out, float lo, float hi, const std::string& where)
		{
			const json* v = Find(o, key, where);
			if (v == nullptr) return;
			if (!v->is_array() || v->size() != 3) { problems.push_back(where + "." + key + " must be 3 numbers"); return; }
			float c[3] = {};
			for (int i = 0; i < 3; ++i)
			{
				if (!(*v)[i].is_number() || !((*v)[i].get<float>() >= lo && (*v)[i].get<float>() <= hi))
				{
					problems.push_back(where + "." + key + " must be 3 numbers in " + Fmt(lo) + " .. " + Fmt(hi));
					return;
				}
				c[i] = (*v)[i].get<float>();
			}
			out = { c[0], c[1], c[2] };
		}
	};
	// a true / false the file must state (no "missing means false")
	inline void Bool(Strict& s, const json& o, const char* key, bool& out, const std::string& where)
	{
		const json* v = s.Find(o, key, where);
		if (v == nullptr) return;
		if (!v->is_boolean()) { s.problems.push_back(where + "." + key + " must be true / false"); return; }
		out = v->get<bool>();
	}
}