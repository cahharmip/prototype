#include "ActorFile.h"
#include "RenamedIds.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../../../Engine/pch.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

using nlohmann::json;

namespace
{
	// One reader per file: every check appends a line to `problems` and goes on, so the refusal lists them all.
	struct Reader
	{
		std::vector<std::string>& problems;
		void Bad(const std::string& where, const std::string& what) { problems.push_back(where + ": " + what); }

		bool Str(const json& j, const char* key, std::string& out, const std::string& where, bool required = true)
		{
			auto it = j.find(key);
			if (it == j.end()) { if (required) Bad(where, std::string("\"") + key + "\" is missing"); return false; }
			if (!it->is_string() || it->get<std::string>().empty()) { Bad(where, std::string("\"") + key + "\" must be non-empty text"); return false; }
			out = it->get<std::string>();
			return true;
		}
		bool Num(const json& j, const char* key, float& out, const std::string& where, bool required = true)
		{
			auto it = j.find(key);
			if (it == j.end()) { if (required) Bad(where, std::string("\"") + key + "\" is missing"); return false; }
			if (it->is_boolean()) { out = it->get<bool>() ? 1.0f : 0.0f; return true; } // a bool param compares 1 / 0
			if (!it->is_number()) { Bad(where, std::string("\"") + key + "\" must be a number"); return false; }
			out = it->get<float>();
			return true;
		}
		bool Int(const json& j, const char* key, int& out, const std::string& where, bool required, int minimum)
		{
			auto it = j.find(key);
			if (it == j.end()) { if (required) Bad(where, std::string("\"") + key + "\" is missing"); return false; }
			if (!it->is_number_integer() || it->get<long long>() < minimum)
			{
				Bad(where, std::string("\"") + key + "\" must be a whole number >= " + std::to_string(minimum));
				return false;
			}
			out = it->get<int>();
			return true;
		}
		bool Bool(const json& j, const char* key, bool& out, const std::string& where)
		{
			auto it = j.find(key);
			if (it == j.end()) return false;
			if (!it->is_boolean()) { Bad(where, std::string("\"") + key + "\" must be true / false"); return false; }
			out = it->get<bool>();
			return true;
		}
		const json* Array(const json& j, const char* key, const std::string& where, bool required = false)
		{
			auto it = j.find(key);
			if (it == j.end()) { if (required) Bad(where, std::string("\"") + key + "\" is missing"); return nullptr; }
			if (!it->is_array()) { Bad(where, std::string("\"") + key + "\" must be a list"); return nullptr; }
			return &*it;
		}
	};

	template <class T>
	int IndexOf(const std::vector<T>& list, const std::string& id)
	{
		for (size_t i = 0; i < list.size(); ++i) if (list[i].id == id) return (int)i;
		return -1;
	}

	// how a row's number reads in the why-not trace: 0, 0.25, 3 (not 0.000000)
	std::string Shown(float v)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%g", v);
		return buf;
	}

	bool ParseOp(const std::string& s, RequireTag::Op& op)
	{
		static const struct { const char* text; RequireTag::Op op; } kOps[] = {
			{ "==", RequireTag::Op::Eq }, { "!=", RequireTag::Op::Ne }, { "<", RequireTag::Op::Lt }, { "<=", RequireTag::Op::Le }, { ">", RequireTag::Op::Gt }, { ">=", RequireTag::Op::Ge } };
		for (const auto& o : kOps) if (s == o.text) { op = o.op; return true; }
		return false;
	}

	struct Loader
	{
		Reader r;
		ActorRuntime& actor;
		const ActorLoadContext& ctx;
		bool hitRowsAllowed = false; // true only while "hitRules" / "staggerWhen" are read: no hit is in view elsewhere

		bool KnownEvent(const std::string& id) const
		{
			return actor.FindEventDecl(id) >= 0 || std::find(ctx.externalEvents.begin(), ctx.externalEvents.end(), id) != ctx.externalEvents.end();
		}

		void ReadTags(const json& owner, const char* key, std::vector<RequireTag>& out, const std::string& where)
		{
			const json* list = r.Array(owner, key, where);
			if (list == nullptr) return;
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = where + "." + key + "[" + std::to_string(i) + "]";
				RequireTag row;
				if (ReadTag((*list)[i], row, w)) out.push_back(std::move(row));
			}
		}

		bool ReadTag(const json& j, RequireTag& row, const std::string& w)
		{
			if (!j.is_object()) { r.Bad(w, "a row must be an object"); return false; }
			static const char* kGroups[] = { "input", "stat", "attribute", "effect", "current", "event", "taskDone", "mode", "hit" };
			int groups = 0;
			for (const char* g : kGroups) groups += j.contains(g) ? 1 : 0;
			if (groups != 1) { r.Bad(w, "a row names exactly one of input / stat / effect / current / event / taskDone / mode / hit"); return false; }
			bool negate = false;
			r.Bool(j, "not", negate, w);
			row.expect = !negate;
			std::string id, opText = "==";
			const bool hasOp = j.contains("op");
			if (hasOp) r.Str(j, "op", opText, w);
			if (!ParseOp(opText, row.op)) { r.Bad(w, "unknown op \"" + opText + "\" (use == != < <= > >=)"); return false; }
			std::string prefix = negate ? "not " : "";

			if (j.contains("input"))
			{
				row.group = RequireTag::Group::Input;
				if (!actor.behaviorDef.isReadInput) { r.Bad(w, "an input row needs the behavior's isReadInput (D-53)"); return false; }
				if (!r.Str(j, "input", id, w)) return false;
				row.index = actor.input.Find(id);
				if (row.index < 0) { r.Bad(w, "unknown input action \"" + id + "\""); return false; }
				std::string is = "pressed";
				if (j.contains("is")) r.Str(j, "is", is, w);
				if (is == "pressed") row.inputIs = RequireTag::InputIs::Pressed;
				else if (is == "held") row.inputIs = RequireTag::InputIs::Held;
				else if (is == "released") row.inputIs = RequireTag::InputIs::Released;
				else { r.Bad(w, "\"is\" must be pressed / held / released"); return false; }
				if (actor.input.Defs()[row.index].isAxis && row.inputIs != RequireTag::InputIs::Held)
				{
					r.Bad(w, "\"" + id + "\" is an axis: a row can only ask whether it is held");
					return false;
				}
				row.text = prefix + "input " + id + " is " + is;
			}
			else if (j.contains("stat") || j.contains("attribute"))
			{
				row.group = RequireTag::Group::Stat;
				if (!r.Str(j, j.contains("stat") ? "stat" : "attribute", id, w)) return false;
				row.index = actor.stats.Find(id);
				if (row.index < 0) { r.Bad(w, "unknown stat \"" + id + "\""); return false; }
				if (auto v = j.find("value"); v != j.end() && v->is_string())
				{
					if (v->get<std::string>() != "max") { r.Bad(w, "\"value\" is a number or \"max\" (the stat's max)"); return false; }
					row.valueIsMax = true;
				}
				else if (!r.Num(j, "value", row.value, w)) return false;
				row.compare = true;
				row.text = prefix + "stat " + id + " " + opText + " " + (row.valueIsMax ? std::string("max") : Shown(row.value));
			}
			else if (j.contains("effect"))
			{
				row.group = RequireTag::Group::Effect;
				if (!r.Str(j, "effect", id, w)) return false;
				row.index = IndexOf(actor.effectDefs, id);
				if (row.index < 0) { r.Bad(w, "unknown effect \"" + id + "\""); return false; }
				if (j.contains("stacks"))
				{
					if (!r.Num(j, "stacks", row.value, w)) return false;
					row.compare = true;
					row.text = prefix + "effect " + id + " stacks " + opText + " " + Shown(row.value);
				}
				else
				{
					if (hasOp) { r.Bad(w, "an effect row compares with \"op\" only together with \"stacks\""); return false; }
					row.text = prefix + "effect " + id + " is on";
				}
			}
			else if (j.contains("current"))
			{
				row.group = RequireTag::Group::Current;
				if (!r.Str(j, "current", id, w)) return false;
				row.id = id;
				if (!r.Num(j, "value", row.value, w)) return false;
				row.compare = true;
				row.text = prefix + "current " + id + " " + opText + " " + Shown(row.value);
			}
			else if (j.contains("event"))
			{
				row.group = RequireTag::Group::Event;
				if (!r.Str(j, "event", id, w)) return false;
				if (!KnownEvent(id)) { r.Bad(w, "unknown event \"" + id + "\" (declare it in \"events\")"); return false; }
				row.id = id;
				row.text = prefix + "event " + id + " is on the board";
			}
			else if (j.contains("mode"))
			{
				row.group = RequireTag::Group::Mode;
				if (!r.Str(j, "mode", id, w)) return false;
				row.index = actor.modes.Find(id);
				if (row.index < 0) { r.Bad(w, "unknown mode \"" + id + "\" (declare it in \"modes\")"); return false; }
				std::string is;
				if (!r.Str(j, "is", is, w)) return false;
				const ModeDecl& mode = actor.modes.Decls()[row.index];
				row.option = mode.FindOption(is);
				if (row.option < 0) { r.Bad(w, "mode \"" + id + "\" has no option \"" + is + "\""); return false; }
				if (hasOp) { r.Bad(w, "a mode row has no \"op\" (it asks \"is\" one option; \"not\" for the opposite)"); return false; }
				row.text = prefix + "mode " + id + " is " + is;
			}
			else if (j.contains("hit"))
			{
				row.group = RequireTag::Group::Hit;
				if (!hitRowsAllowed) { r.Bad(w, "a hit row is read only in \"hitRules\" and \"staggerWhen\" (no hit is in view anywhere else)"); return false; }
				if (!r.Str(j, "hit", id, w)) return false;
				if (id != "counterMove") { r.Bad(w, "unknown hit fact \"" + id + "\" (counterMove)"); return false; }
				if (hasOp) { r.Bad(w, "a hit row has no \"op\" (\"not\" for the opposite)"); return false; }
				row.id = id;
				row.text = prefix + "the hit is a " + id;
			}
			else
			{
				row.group = RequireTag::Group::TaskDone;
				bool on = false;
				if (!r.Bool(j, "taskDone", on, w) || !on) { r.Bad(w, "\"taskDone\" must be true (use \"not\" for the opposite)"); return false; }
				row.text = prefix + "task done";
			}
			return true;
		}

		void ReadActions(const json& owner, const char* key, std::vector<DataAction>& out, const std::string& where, const StateDef& state)
		{
			const json* list = r.Array(owner, key, where);
			if (list == nullptr) return;
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = where + "." + key + "[" + std::to_string(i) + "]";
				const json& j = (*list)[i];
				if (!j.is_object()) { r.Bad(w, "an action must be an object"); continue; }
				std::string what, id;
				if (!r.Str(j, "do", what, w)) continue;
				DataAction a;
				if (what == "AddEffect" || what == "RemoveEffect")
				{
					a.what = what == "AddEffect" ? DataAction::Do::AddEffect : DataAction::Do::RemoveEffect;
					if (!r.Str(j, "effect", id, w)) continue;
					a.index = IndexOf(actor.effectDefs, id);
					if (a.index < 0) { r.Bad(w, "unknown effect \"" + id + "\""); continue; }
				}
				else if (what == "Post")
				{
					a.what = DataAction::Do::Post;
					if (!r.Str(j, "event", id, w)) continue;
					a.index = actor.FindEventDecl(id);
					if (a.index < 0) { r.Bad(w, "Post needs an event declared in \"events\" (it carries the lifetime): \"" + id + "\""); continue; }
					std::string to = "self";
					if (j.contains("to")) r.Str(j, "to", to, w);
					if (to != "self" && to != "director") { r.Bad(w, "\"to\" must be self / director"); continue; }
					a.toDirector = to == "director";
				}
				else if (what == "Consume")
				{
					a.what = DataAction::Do::Consume;
					if (!r.Str(j, "event", id, w)) continue;
					if (!KnownEvent(id)) { r.Bad(w, "unknown event \"" + id + "\""); continue; }
					a.id = id;
				}
				else if (what == "SetParam")
				{
					a.what = DataAction::Do::SetParam;
					if (!r.Str(j, "param", id, w)) continue;
					a.index = ParamTable::FindIn(state.params, id);
					if (a.index < 0) { r.Bad(w, "state \"" + state.id + "\" (and its parents) declare no param \"" + id + "\""); continue; }
					if (!r.Num(j, "value", a.value, w)) continue;
				}
				else if (what == "ClearInputBuffer") a.what = DataAction::Do::ClearInputBuffer;
				else { r.Bad(w, "unknown action \"" + what + "\" (AddEffect RemoveEffect Post Consume SetParam ClearInputBuffer)"); continue; }
				out.push_back(a);
			}
		}

		void ReadParams(const json& s, StateDef& state, const std::string& where)
		{
			const json* list = r.Array(s, "params", where);
			if (list == nullptr) return;
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = where + ".params[" + std::to_string(i) + "]";
				const json& p = (*list)[i];
				if (!p.is_object()) { r.Bad(w, "a param must be an object"); continue; }
				ParamDecl d;
				std::string type;
				bool ok = r.Str(p, "id", d.id, w) & r.Str(p, "name", d.name, w) & r.Str(p, "type", type, w) & r.Num(p, "default", d.defaultValue, w);
				if (!ok) continue;
				r.Bool(p, "keepOnRestart", d.keepOnRestart, w);
				if (type == "bool") d.type = ParamType::Bool;
				else if (type == "int") d.type = ParamType::Int;
				else if (type == "float") d.type = ParamType::Float;
				else { r.Bad(w, "\"type\" must be bool / int / float"); continue; }
				if (ParamTable::FindIn(state.ownParams, d.id) >= 0) { r.Bad(w, "param \"" + d.id + "\" is declared twice"); continue; }
				state.ownParams.push_back(d);
			}
		}

		void ReadState(const json& s, LayerDef& layer, const std::string& w)
		{
			StateDef state;
			if (!s.is_object()) { r.Bad(w, "a state must be an object"); return; }
			r.Str(s, "id", state.id, w);
			r.Str(s, "name", state.name, w);
			const std::string where = w + " (" + state.id + ")";
			if (!state.id.empty() && IndexOf(layer.states, state.id) >= 0) r.Bad(where, "state id \"" + state.id + "\" is used twice");
			r.Bool(s, "group", state.group, where);
			std::string parent;
			if (r.Str(s, "parent", parent, where, false))
			{
				state.parent = IndexOf(layer.states, parent);
				if (state.parent < 0) r.Bad(where, "parent \"" + parent + "\" must be a group listed BEFORE this state");
				else if (!layer.states[state.parent].group) r.Bad(where, "parent \"" + parent + "\" is not a group");
			}
			ReadParams(s, state, where);
			// the instance schema: the parent's first (same slots as in the parent), then this state's own
			if (state.parent >= 0) state.params = layer.states[state.parent].params;
			for (const ParamDecl& d : state.ownParams)
			{
				int at = ParamTable::FindIn(state.params, d.id);
				if (at < 0) state.params.push_back(d);
				else if (state.params[at].type != d.type) r.Bad(where, "param \"" + d.id + "\" changes its parent's type");
				else state.params[at].defaultValue = d.defaultValue; // a child overrides the inherited default only
			}

			ReadTags(s, "require", state.require, where);
			ReadTags(s, "exit", state.exit, where);
			if (s.contains("leaveWhen"))
			{
				const json& lw = s["leaveWhen"];
				if (lw.is_string() && lw.get<std::string>() == "always") state.leaveKind = StateDef::Leave::Always;
				else if (lw.is_string() && lw.get<std::string>() == "never") state.leaveKind = StateDef::Leave::Never;
				else if (lw.is_array()) { state.leaveKind = StateDef::Leave::Rows; ReadTags(s, "leaveWhen", state.leaveWhen, where); }
				else r.Bad(where, "\"leaveWhen\" must be rows, \"always\" or \"never\"");
			}
			r.Bool(s, "forced", state.forced, where);
			r.Bool(s, "restartable", state.restartable, where);
			r.Bool(s, "final", state.final, where);
			ReadActions(s, "onEnter", state.onEnter, where, state);
			if (const json* list = r.Array(s, "reactions", where))
			{
				for (size_t i = 0; i < list->size(); ++i)
				{
					const std::string rw = where + ".reactions[" + std::to_string(i) + "]";
					const json& rj = (*list)[i];
					if (!rj.is_object()) { r.Bad(rw, "a reaction must be an object"); continue; }
					Reaction reaction;
					ReadTags(rj, "when", reaction.when, rw);
					ReadActions(rj, "do", reaction.actions, rw, state);
					if (reaction.when.empty()) r.Bad(rw, "a reaction needs at least one \"when\" row");
					state.reactions.push_back(std::move(reaction));
				}
			}

			const bool hasTask = s.contains(kTaskFileKey);
			if (state.group)
			{
				if (hasTask) r.Bad(where, std::string("a group runs no ") + kTaskLabel + " (only leaves do)");
				if (!state.exit.empty() || state.forced || state.restartable || state.final || !state.onEnter.empty())
					r.Bad(where, "a group has no exit / forced / restartable / final / onEnter: it is never the current state");
			}
			else if (!hasTask) r.Bad(where, std::string("a leaf names its ") + kTaskLabel + " (\"" + kTaskFileKey + "\": an id, or \"" + kTodoTaskId + "\")");
			else if (r.Str(s, kTaskFileKey, state.taskId, where))
			{
				if (state.taskId != kTodoTaskId)
				{
					state.task = TaskRegistry::Create(state.taskId);
					if (!state.task) r.Bad(where, std::string("no ") + kTaskLabel + " \"" + state.taskId + "\" is registered (a wanted one is \"" + kTodoTaskId + "\", D-05)");
					else
					{
						static const json kNoTuning = json::object();
						auto t = s.find("tuning");
						std::vector<std::string> taskProblems;
						state.task->Configure(t != s.end() ? *t : kNoTuning, state.params, actor.behavior.Instance(), taskProblems);
						for (const std::string& p : taskProblems) r.Bad(where, p);
					}
				}
			}
			state.selectable = !state.require.empty();
			for (int p = state.parent; p >= 0; p = layer.states[p].parent)
				state.selectable |= !layer.states[p].require.empty();
			// only a BUFFERED press is used up on enter: an unbuffered action never fills the slot, and clearing the
			// slot for it would throw away another action's waiting press
			const auto usesSlot = [this](const RequireTag& row)
			{
				return row.group == RequireTag::Group::Input && row.inputIs == RequireTag::InputIs::Pressed && row.expect &&
					actor.input.Defs()[row.index].bufferFrames > 0;
			};
			for (int p = state.parent; p >= 0; p = layer.states[p].parent)
				state.consumesInput |= std::any_of(layer.states[p].require.begin(), layer.states[p].require.end(), usesSlot);
			state.consumesInput |= std::any_of(state.require.begin(), state.require.end(), usesSlot);
			layer.states.push_back(std::move(state));
		}

		void ReadBehavior(const json& root)
		{
			auto b = root.find("behavior");
			if (b == root.end() || !b->is_object()) { r.Bad("behavior", "missing (an empty behavior is { \"layers\": [] })"); return; }
			r.Bool(*b, "isReadInput", actor.behaviorDef.isReadInput, "behavior");
			const json* layers = r.Array(*b, "layers", "behavior", true);
			if (layers == nullptr) return;
			for (size_t li = 0; li < layers->size(); ++li)
			{
				const std::string lw = "behavior.layers[" + std::to_string(li) + "]";
				const json& lj = (*layers)[li];
				if (!lj.is_object()) { r.Bad(lw, "a layer must be an object"); continue; }
				actor.behaviorDef.layers.emplace_back();
				LayerDef& layer = actor.behaviorDef.layers.back();
				r.Str(lj, "id", layer.id, lw);
				r.Str(lj, "name", layer.name, lw);
				if (const json* states = r.Array(lj, "states", lw, true))
					for (size_t si = 0; si < states->size(); ++si) ReadState((*states)[si], layer, lw + ".states[" + std::to_string(si) + "]");

				auto leaf = [&](const char* key, int& out, bool required)
				{
					std::string id;
					if (!r.Str(lj, key, id, lw, required)) return;
					out = IndexOf(layer.states, id);
					if (out < 0) r.Bad(lw, std::string(key) + " \"" + id + "\" is not a state of this layer");
					else if (layer.states[out].group) { r.Bad(lw, std::string(key) + " \"" + id + "\" is a group (it must be a leaf)"); out = -1; }
				};
				leaf("initial", layer.initial, !layer.states.empty());
				leaf("fallback", layer.fallback, false);
				bool anyExit = std::any_of(layer.states.begin(), layer.states.end(), [](const StateDef& s) { return !s.exit.empty(); });
				if (anyExit && layer.fallback < 0) r.Bad(lw, "exit rows need a \"fallback\" state to go to");
			}

			// current-state rows: one slot per state of layer 0 (a candidate asks whatever state is current)
			if (actor.behaviorDef.layers.empty()) return;
			for (StateDef& s : actor.behaviorDef.layers[0].states)
			{
				BindCurrentRows(s.require); BindCurrentRows(s.exit); BindCurrentRows(s.leaveWhen);
				for (Reaction& re : s.reactions) BindCurrentRows(re.when);
			}
		}

		void BindCurrentRows(std::vector<RequireTag>& rows)
		{
			const LayerDef& layer0 = actor.behaviorDef.layers[0];
			for (RequireTag& row : rows)
			{
				if (row.group != RequireTag::Group::Current) continue;
				bool anywhere = false;
				for (const StateDef& s : layer0.states)
				{
					int slot = ParamTable::FindIn(s.params, row.id);
					row.currentSlot.push_back(slot);
					anywhere |= slot >= 0;
				}
				if (!anywhere) r.Bad("behavior", "row \"" + row.text + "\": no state declares a param \"" + row.id + "\"");
			}
		}

		void Read(const json& root)
		{
			if (!root.is_object()) { r.Bad("file", "the top level must be an object"); return; }
			int version = 0;
			if (r.Int(root, "version", version, "file", true, 1) && version != 1) r.Bad("file", "version " + std::to_string(version) + " is not known (1)");
			r.Str(root, "id", actor.id, "file");
			r.Str(root, "name", actor.name, "file");

			// files written before the rename say "attributes", and "base" for the default: still read
			const char* statsKey = root.contains("stats") || !root.contains("attributes") ? "stats" : "attributes";
			if (const json* list = r.Array(root, statsKey, "file"))
				for (size_t index = 0; index < list->size(); ++index)
				{
					const std::string where = std::string(statsKey) + "[" + std::to_string(index) + "]";
					const json& entry = (*list)[index];
					StatDecl decl;
					if (!entry.is_object()) { r.Bad(where, "must be an object"); continue; }
					const char* defaultKey = entry.contains("default") || !entry.contains("base") ? "default" : "base";
					const bool isValid = r.Str(entry, "id", decl.id, where) & r.Str(entry, "name", decl.name, where) &
						r.Num(entry, defaultKey, decl.defaultValue, where) & r.Num(entry, "min", decl.min, where) & r.Num(entry, "max", decl.max, where);
					if (const auto unit = entry.find("unit"); unit != entry.end())
					{
						if (unit->is_string()) decl.unit = unit->get<std::string>(); // empty = a plain count
						else r.Bad(where, "\"unit\" must be text");
					}
					if (!isValid) continue;
					if (decl.min > decl.max || decl.defaultValue < decl.min || decl.defaultValue > decl.max) { r.Bad(where, "needs min <= default <= max"); continue; }
					if (!actor.stats.Declare(decl)) r.Bad(where, "stat \"" + decl.id + "\" is declared twice");
				}

			std::vector<InputActionDef> inputs;
			if (const json* list = r.Array(root, "inputActions", "file"))
				for (size_t i = 0; i < list->size(); ++i)
				{
					const std::string w = "inputActions[" + std::to_string(i) + "]";
					const json& a = (*list)[i];
					InputActionDef d;
					if (!a.is_object()) { r.Bad(w, "must be an object"); continue; }
					bool ok = r.Str(a, "id", d.id, w) & r.Str(a, "name", d.name, w) & r.Int(a, "bufferFrames", d.bufferFrames, w, true, 0);
					d.isAxis = a.is_object() && a.contains("axis");
					if (d.isAxis)
					{
						// { "up": ["W"], "down": ["S"], "left": ["A"], "right": ["D"], "stick": "Left" }
						const json& ax = a["axis"];
						if (!ax.is_object()) { r.Bad(w, "\"axis\" must be an object"); ok = false; }
						else
						{
							const std::pair<const char*, std::vector<int>*> sides[] = { { "up", &d.axis.up }, { "down", &d.axis.down }, { "left", &d.axis.left }, { "right", &d.axis.right } };
							for (const auto& [key, out] : sides)
								if (const json* list = r.Array(ax, key, w + ".axis"))
									for (const json& kj : *list)
									{
										const int k = kj.is_string() ? InputKeyFromName(kj.get<std::string>()) : -1;
										if (k < 0) { r.Bad(w + ".axis." + key, "unknown key " + kj.dump()); ok = false; }
										else out->push_back(k);
									}
							std::string stick;
							if (r.Str(ax, "stick", stick, w + ".axis", false))
							{
								if (stick == "Left") d.axis.leftStick = true;
								else { r.Bad(w + ".axis", "\"stick\" must be \"Left\""); ok = false; }
							}
						}
						if (d.bufferFrames != 0) { r.Bad(w, "an axis is never buffered (bufferFrames 0)"); ok = false; }
						if (a.contains("buttons")) { r.Bad(w, "an axis has no \"buttons\" (it has \"axis\")"); ok = false; }
					}
					else if (const json* buttons = r.Array(a, "buttons", w, true))
						for (const json& bj : *buttons)
						{
							const std::string b = bj.is_string() ? bj.get<std::string>() : std::string();
							if (int k = InputKeyFromName(b); k >= 0) d.keys.push_back(k);
							else if (int m = InputMouseFromName(b); m >= 0) d.mouse.push_back(m);
							else if (int p = InputPadFromName(b); p >= 0) d.pad.push_back(p);
							else { r.Bad(w, "unknown button \"" + b + "\""); ok = false; }
						}
					if (!ok) continue;
					if (IndexOf(inputs, d.id) >= 0) { r.Bad(w, "input action \"" + d.id + "\" is declared twice"); continue; }
					inputs.push_back(d);
				}
			actor.input.SetDefs(std::move(inputs));

			if (const json* list = r.Array(root, "effects", "file"))
				for (size_t i = 0; i < list->size(); ++i)
				{
					const std::string w = "effects[" + std::to_string(i) + "]";
					const json& e = (*list)[i];
					EffectDef d;
					std::string clock = "world";
					if (!e.is_object()) { r.Bad(w, "must be an object"); continue; }
					bool ok = r.Str(e, "id", d.id, w) & r.Str(e, "name", d.name, w) & r.Str(e, "tag", d.tag, w) &
						r.Int(e, "durationFrames", d.durationFrames, w, true, 0) & r.Int(e, "maxStacks", d.maxStacks, w, true, 1) & r.Str(e, "clock", clock, w);
					if (!ParseClock(clock, d.clock)) { r.Bad(w, "\"clock\" must be real / world / owner"); ok = false; }
					r.Str(e, "announce", d.announce, w, false); // checked against "events" once they are read
					if (const json* mods = r.Array(e, "modifiers", w))
						for (size_t m = 0; m < mods->size(); ++m)
						{
							const std::string mw = w + ".modifiers[" + std::to_string(m) + "]";
							const json& mj = (*mods)[m];
							ModifierDef md;
							std::string op;
							if (!mj.is_object() || !r.Str(mj, mj.contains("stat") || !mj.contains("attribute") ? "stat" : "attribute", md.stat, mw) || !r.Str(mj, "op", op, mw) || !r.Num(mj, "amount", md.amount, mw)) { ok = false; continue; }
							if (!ParseModifierOp(op, md.op)) { r.Bad(mw, "\"op\" must be add / multiply / multiplyPerStack"); ok = false; continue; }
							if (actor.stats.Find(md.stat) < 0) { r.Bad(mw, "unknown stat \"" + md.stat + "\""); ok = false; continue; }
							d.modifiers.push_back(md);
						}
					if (!ok) continue;
					if (IndexOf(actor.effectDefs, d.id) >= 0) { r.Bad(w, "effect \"" + d.id + "\" is declared twice"); continue; }
					actor.effectDefs.push_back(d);
				}

			if (const json* list = r.Array(root, "events", "file"))
				for (size_t i = 0; i < list->size(); ++i)
				{
					const std::string w = "events[" + std::to_string(i) + "]";
					const json& e = (*list)[i];
					EventDecl d;
					std::string lifetime, clock;
					if (!e.is_object()) { r.Bad(w, "must be an object"); continue; }
					bool ok = r.Str(e, "id", d.id, w) & r.Str(e, "name", d.name, w) & r.Str(e, "lifetime", lifetime, w) & r.Str(e, "clock", clock, w);
					if (!ParseLifetime(lifetime, d.lifetime)) { r.Bad(w, "\"lifetime\" must be tick / untilConsumed / durationFrames"); ok = false; }
					if (!ParseClock(clock, d.clock)) { r.Bad(w, "\"clock\" must be real / world / owner"); ok = false; }
					if (d.lifetime == EventLifetime::DurationFrames)
					{
						int frames = 0;
						if (r.Int(e, "durationFrames", frames, w, true, 1)) d.durationFrames = (float)frames; else ok = false;
					}
					if (!ok) continue;
					if (actor.FindEventDecl(d.id) >= 0) { r.Bad(w, "event \"" + d.id + "\" is declared twice"); continue; }
					actor.eventDecls.push_back(d);
				}

			for (const EffectDef& d : actor.effectDefs)
				if (!d.announce.empty() && actor.FindEventDecl(d.announce) < 0)
					r.Bad("effect " + d.id, "\"announce\": \"" + d.announce + "\" is not one of the file's \"events\"");

			ReadModes(root);
			ReadBehavior(root);
			ReadHitRules(root);
			ReadStaggerWhen(root);
			ReadVerdictReactions(root);
			ReadTags(root, "counterBoxWhen", actor.counterBoxWhen, "file");
			if (!actor.behaviorDef.layers.empty()) BindCurrentRows(actor.counterBoxWhen);
		}

		// "modes": [ { "id": "rushGain", "name": "Rush gain", "default": "auto", "headlessFlag": "--rush-mode",
		//              "options": [ { "id": "auto", "name": "Auto-gain" }, { "id": "store", "name": "Store button" } ] } ]
		// before the behavior: its rows bind to the mode and option ids
		void ReadModes(const json& root)
		{
			const json* list = r.Array(root, "modes", "file");
			if (list == nullptr) return;
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = "modes[" + std::to_string(i) + "]";
				const json& m = (*list)[i];
				if (!m.is_object()) { r.Bad(w, "must be an object"); continue; }
				ModeDecl d;
				std::string def;
				bool ok = r.Str(m, "id", d.id, w) & r.Str(m, "name", d.name, w) & r.Str(m, "default", def, w);
				r.Str(m, "headlessFlag", d.headlessFlag, w, false);
				if (!d.headlessFlag.empty() && d.headlessFlag.rfind("--", 0) != 0) { r.Bad(w, "\"headlessFlag\" must start with --"); ok = false; }
				if (const json* options = r.Array(m, "options", w, true))
					for (size_t o = 0; o < options->size(); ++o)
					{
						const std::string ow = w + ".options[" + std::to_string(o) + "]";
						const json& oj = (*options)[o];
						ModeOption opt;
						if (!oj.is_object()) { r.Bad(ow, "must be an object"); ok = false; continue; }
						if (!(r.Str(oj, "id", opt.id, ow) & r.Str(oj, "name", opt.name, ow))) { ok = false; continue; }
						if (d.FindOption(opt.id) >= 0) { r.Bad(ow, "option \"" + opt.id + "\" is declared twice"); ok = false; continue; }
						d.options.push_back(opt);
					}
				if (d.options.size() < 2) { r.Bad(w, "a mode needs at least two options (it is a switch)"); ok = false; }
				d.defaultOption = d.FindOption(def);
				if (!def.empty() && d.defaultOption < 0) { r.Bad(w, "\"default\" \"" + def + "\" is not one of its options"); ok = false; }
				for (const ModeDecl& other : actor.modes.Decls())
					if (!d.headlessFlag.empty() && other.headlessFlag == d.headlessFlag) { r.Bad(w, "\"headlessFlag\" " + d.headlessFlag + " is already the flag of mode \"" + other.id + "\""); ok = false; }
				if (!ok) continue;
				if (!actor.modes.Declare(d)) r.Bad(w, "mode \"" + d.id + "\" is declared twice");
			}
		}

		// "hitRules": [ { "when": [rows], "hitType": "PerfectDodge" } ]: how the body classifies a hit that reaches it
		// (the victim's own business, S2a: pure, no attribute write). File order: the first rule that holds wins.
		void ReadHitRules(const json& root)
		{
			const json* list = r.Array(root, "hitRules", "file");
			if (list == nullptr) return;
			static const char* kTypes[] = { "Absorbed", "PerfectDodge", "Counter" }; // Normal is what no rule changes
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = "hitRules[" + std::to_string(i) + "]";
				const json& h = (*list)[i];
				if (!h.is_object()) { r.Bad(w, "must be an object"); continue; }
				HitRule rule;
				hitRowsAllowed = true;
				ReadTags(h, "when", rule.when, w);
				hitRowsAllowed = false;
				if (rule.when.empty()) r.Bad(w, "a hit rule needs at least one \"when\" row");
				if (!r.Str(h, "hitType", rule.hitType, w)) continue;
				if (std::find_if(std::begin(kTypes), std::end(kTypes), [&](const char* t) { return rule.hitType == t; }) == std::end(kTypes))
					r.Bad(w, "\"hitType\" must be Absorbed / PerfectDodge / Counter");
				actor.hitRules.push_back(std::move(rule));
			}
			if (actor.behaviorDef.layers.empty()) return;
			for (HitRule& rule : actor.hitRules) BindCurrentRows(rule.when);
		}

		// "staggerWhen": [rows]: a hit adds stagger only while every row holds (no list = always). Same rows as a hit rule
		// (the enemy takes no stagger while it already reacts: its "hurtable" param)
		// "verdictReactions": [ { "event": "StaggerBroke", "when": [rows], "reaction": "hurt", "hold": "counter",
		//                         "post": "Staggered", "replay": "hurt", "replayWhen": [rows] } ]: what the body does with a
		// verdict on its board. The body checks the names it is given (reaction kinds, timelines) when it attaches.
		void ReadVerdictReactions(const json& root)
		{
			const json* list = r.Array(root, "verdictReactions", "file");
			if (list == nullptr) return;
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = "verdictReactions[" + std::to_string(i) + "]";
				const json& entry = (*list)[i];
				if (!entry.is_object()) { r.Bad(w, "must be an object"); continue; }
				VerdictReaction reaction;
				if (r.Str(entry, "event", reaction.event, w) && !KnownEvent(reaction.event))
					r.Bad(w, "unknown event \"" + reaction.event + "\" (a verdict, or one of the file's \"events\")");
				ReadTags(entry, "when", reaction.when, w);
				r.Str(entry, "reaction", reaction.reaction, w, false);
				std::string hold;
				if (r.Str(entry, "hold", hold, w, false))
				{
					if (hold == "counter") reaction.counterHold = true;
					else r.Bad(w, "unknown hold \"" + hold + "\" (counter)");
				}
				std::string post;
				if (r.Str(entry, "post", post, w, false))
				{
					reaction.post = actor.FindEventDecl(post);
					if (reaction.post < 0) r.Bad(w, "\"post\": \"" + post + "\" is not one of the file's \"events\"");
				}
				r.Str(entry, "replay", reaction.replay, w, false);
				ReadTags(entry, "replayWhen", reaction.replayWhen, w);
				if (reaction.replay.empty() && !reaction.replayWhen.empty()) r.Bad(w, "\"replayWhen\" without a \"replay\" timeline");
				actor.verdictReactions.push_back(std::move(reaction));
			}
			if (actor.behaviorDef.layers.empty()) return;
			for (VerdictReaction& reaction : actor.verdictReactions) { BindCurrentRows(reaction.when); BindCurrentRows(reaction.replayWhen); }
		}

		void ReadStaggerWhen(const json& root)
		{
			hitRowsAllowed = true;
			ReadTags(root, "staggerWhen", actor.staggerWhen, "file");
			hitRowsAllowed = false;
			if (!actor.behaviorDef.layers.empty()) BindCurrentRows(actor.staggerWhen);
		}
	};
}

std::unique_ptr<ActorRuntime> LoadActorText(const std::string& text, const std::string& fileLabel, const ActorLoadContext& ctx,
	std::vector<std::string>& problems)
{
	json root = json::parse(text, nullptr, false);
	if (root.is_discarded()) { problems.push_back("not valid JSON"); return nullptr; }
	RenamedIds::Check(root, problems);
	auto actor = std::make_unique<ActorRuntime>();
	actor->file = fileLabel;
	actor->Wire(); // before reading: Task Configure binds against the behavior's instance table
	Loader loader{ Reader{ problems }, *actor, ctx };
	loader.Read(root);
	if (!problems.empty()) return nullptr;
	actor->Wire();
	return actor;
}

std::unique_ptr<ActorRuntime> LoadActorFile(const std::string& path, const ActorLoadContext& ctx, std::vector<std::string>& problems)
{
	std::ifstream f(path, std::ios::binary);
	if (!f) { problems.push_back("cannot open the file"); return nullptr; }
	std::stringstream ss;
	ss << f.rdbuf();
	return LoadActorText(ss.str(), path, ctx, problems);
}

RefusedActorFile::RefusedActorFile(const std::filesystem::path& path)
{
	const std::u8string utf8 = path.u8string();
	file.assign(utf8.begin(), utf8.end());
}

std::string RefusedActorFile::Heading() const
{
	return "ACTOR REFUSED " + file + " (" + std::to_string(problems.size()) + " problems, nothing of it runs):";
}

void LogRefusedActor(const RefusedActorFile& refused)
{
	std::wstring msg = Debug::ToWideString(refused.Heading().c_str()) + L"\n";
	for (const std::string& line : refused.problems) msg += L"  - " + Debug::ToWideString(line.c_str()) + L"\n";
	Debug::Log(msg);
}

std::vector<std::unique_ptr<ActorRuntime>> LoadActorFolder(const std::string& folder, const ActorLoadContext& ctx,
	std::vector<RefusedActorFile>* refused)
{
	std::vector<std::unique_ptr<ActorRuntime>> actors;
	std::error_code ec;
	std::vector<std::filesystem::path> files;
	if (std::filesystem::is_directory(folder, ec))
		for (const auto& entry : std::filesystem::directory_iterator(folder, ec))
		{
			const std::string name = entry.path().filename().string();
			if (entry.is_regular_file() && name.size() > 11 && name.compare(name.size() - 11, 11, ".actor.json") == 0) files.push_back(entry.path());
		}
	std::sort(files.begin(), files.end()); // a fixed order: the same actor list on every machine
	for (const std::filesystem::path& p : files)
	{
		RefusedActorFile verdict(p);
		std::unique_ptr<ActorRuntime> actor = LoadActorFile(p.string(), ctx, verdict.problems);
		if (!actor)
		{
			LogRefusedActor(verdict);
			if (refused != nullptr) refused->push_back(std::move(verdict));
			continue;
		}
		if (ctx.startBehavior) actor->behavior.Start();
		actors.push_back(std::move(actor));
	}
	std::wstring list;
	for (const auto& a : actors) list += (list.empty() ? L" (" : L", ") + Debug::ToWideString(a->id.c_str());
	if (!list.empty()) list += L")";
	Debug::Log(L"actors: " + std::to_wstring(actors.size()) + list + L" loaded from " + Debug::ToWideString(folder.c_str()) + L"\n");
	return actors;
}
