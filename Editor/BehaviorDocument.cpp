#include "BehaviorDocument.h"
#include "../Game/Actor/Runtime/Task.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
	OrderedJson* MutableStates(OrderedJson& doc, int layer)
	{
		if (!doc.is_object() || !doc.contains("behavior")) return nullptr;
		OrderedJson& b = doc["behavior"];
		if (!b.is_object() || !b.contains("layers") || !b["layers"].is_array()) return nullptr;
		OrderedJson& layers = b["layers"];
		if (layer < 0 || layer >= (int)layers.size() || !layers[layer].is_object()) return nullptr;
		OrderedJson& l = layers[layer];
		if (!l.contains("states") || !l["states"].is_array()) ActorFormat::Set(l, "states", OrderedJson::array(), BehaviorFormat::LayerOrder());
		return &l["states"];
	}

	std::vector<std::string> Ids(const OrderedJson* list)
	{
		std::vector<std::string> out;
		if (list) for (const auto& e : *list) out.push_back(BehaviorFormat::Text(e, "id"));
		return out;
	}

	void AddPicks(const OrderedJson& doc, const char* key, std::vector<BehaviorFormat::Pick>& out)
	{
		auto it = doc.find(key);
		if (it == doc.end() || !it->is_array()) return;
		for (const auto& e : *it)
		{
			const std::string id = BehaviorFormat::Text(e, "id");
			if (id.empty()) continue;
			const std::string name = BehaviorFormat::Text(e, "name");
			out.push_back({ id, name.empty() ? id : name });
		}
	}

	std::string Number(const OrderedJson& v)
	{
		if (v.is_boolean()) return v.get<bool>() ? "yes" : "no";
		if (v.is_string() && v.get<std::string>() == "max") return "max"; // an attribute row against its own max
		if (!v.is_number()) return "?";
		char buf[32];
		snprintf(buf, sizeof(buf), "%g", v.get<double>());
		return buf;
	}

	// the comparison as a designer reads it; "==" on a yes / no value reads "is"
	std::string Compare(const OrderedJson& row, const OrderedJson& value)
	{
		const std::string op = BehaviorFormat::Text(row, "op");
		if (op.empty() || op == "==") return value.is_boolean() ? " is " : " = ";
		if (op == "!=") return " is not ";
		return " " + op + " ";
	}
}

namespace BehaviorFormat
{
	std::string Vocabulary::NameOf(const std::vector<Pick>& list, const std::string& id) const
	{
		for (const Pick& p : list) if (p.id == id) return p.name;
		return id;
	}

	const std::vector<Pick>& Vocabulary::OptionsOf(const std::string& modeId) const
	{
		static const std::vector<Pick> kNone;
		for (size_t i = 0; i < modes.size(); ++i) if (modes[i].id == modeId) return modeOptions[i];
		return kNone;
	}

	Vocabulary Collect(const OrderedJson& doc, int layer, const ActorLoadContext& context)
	{
		Vocabulary v;
		if (!doc.is_object()) return v;
		if (auto b = doc.find("behavior"); b != doc.end() && b->is_object()) v.readInput = b->value("isReadInput", false);
		AddPicks(doc, "inputActions", v.inputs);
		AddPicks(doc, "attributes", v.attributes);
		AddPicks(doc, "effects", v.effects);
		AddPicks(doc, "events", v.events);
		v.ownEvents = v.events.size();
		AddPicks(doc, "modes", v.modes);
		if (auto ms = doc.find("modes"); ms != doc.end() && ms->is_array())
			for (const auto& m : *ms)
				if (!Text(m, "id").empty())
				{
					v.modeOptions.emplace_back();
					AddPicks(m, "options", v.modeOptions.back());
				}
		for (const std::string& e : context.externalEvents)
			if (std::none_of(v.events.begin(), v.events.end(), [&](const Pick& p) { return p.id == e; })) v.events.push_back({ e, e });
		if (const OrderedJson* states = States(doc, layer))
			for (const auto& s : *states)
				if (auto ps = s.find("params"); ps != s.end() && ps->is_array())
					for (const auto& p : *ps)
					{
						const std::string id = Text(p, "id");
						if (!id.empty() && std::none_of(v.params.begin(), v.params.end(), [&](const Pick& k) { return k.id == id; }))
							v.params.push_back({ id, Text(p, "name").empty() ? id : Text(p, "name") });
					}
		v.tasks = TaskRegistry::Ids();
		std::sort(v.tasks.begin(), v.tasks.end());
		return v;
	}

	const std::vector<std::string>& StateOrder()
	{
		static const std::vector<std::string> order = { "id", "name", "parent", "group", kTaskFileKey, "todoNote", "forced", "restartable",
			"final", "leaveWhen", "params", "require", "onEnter", "reactions", "exit", "tuning" };
		return order;
	}

	const std::vector<std::string>& LayerOrder()
	{
		static const std::vector<std::string> order = { "id", "name", "initial", "fallback", "states" };
		return order;
	}

	const OrderedJson* Layers(const OrderedJson& doc)
	{
		if (!doc.is_object()) return nullptr;
		auto b = doc.find("behavior");
		if (b == doc.end() || !b->is_object()) return nullptr;
		auto l = b->find("layers");
		return l != b->end() && l->is_array() ? &*l : nullptr;
	}

	const OrderedJson* States(const OrderedJson& doc, int layer)
	{
		const OrderedJson* layers = Layers(doc);
		if (!layers || layer < 0 || layer >= (int)layers->size() || !(*layers)[layer].is_object()) return nullptr;
		auto s = (*layers)[layer].find("states");
		return s != (*layers)[layer].end() && s->is_array() ? &*s : nullptr;
	}

	std::string Text(const OrderedJson& j, const char* key)
	{
		if (!j.is_object()) return std::string();
		auto it = j.find(key);
		return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
	}

	int IndexOf(const OrderedJson& states, const std::string& id)
	{
		for (size_t i = 0; i < states.size(); ++i) if (Text(states[i], "id") == id) return (int)i;
		return -1;
	}

	int ParentOf(const OrderedJson& states, int state)
	{
		if (state < 0 || state >= (int)states.size()) return -1;
		const std::string parent = Text(states[state], "parent");
		return parent.empty() ? -1 : IndexOf(states, parent);
	}

	int Depth(const OrderedJson& states, int state)
	{
		int depth = 0;
		// bounded: a parent cycle in a hand-edited file must not hang the editor (the loader reports it)
		for (int p = ParentOf(states, state); p >= 0 && depth < (int)states.size(); p = ParentOf(states, p)) ++depth;
		return depth;
	}

	bool IsUnder(const OrderedJson& states, int state, int ancestor)
	{
		int guard = 0;
		for (int p = ParentOf(states, state); p >= 0 && guard < (int)states.size(); p = ParentOf(states, p), ++guard)
			if (p == ancestor) return true;
		return false;
	}

	int SubtreeEnd(const OrderedJson& states, int state)
	{
		int end = state + 1;
		while (end < (int)states.size() && IsUnder(states, end, state)) ++end;
		return end;
	}

	int AddLayer(OrderedJson& doc, const std::string& name)
	{
		if (!doc.is_object()) return -1;
		if (!doc.contains("behavior") || !doc["behavior"].is_object())
			ActorFormat::Set(doc, "behavior", OrderedJson{ { "isReadInput", false }, { "layers", OrderedJson::array() } }, ActorFormat::TopLevelOrder());
		OrderedJson& b = doc["behavior"];
		if (!b.contains("layers") || !b["layers"].is_array()) b["layers"] = OrderedJson::array();
		OrderedJson layer = OrderedJson::object();
		layer["id"] = ActorWorkspace::MakeId(name, Ids(&b["layers"]));
		layer["name"] = name;
		layer["states"] = OrderedJson::array();
		b["layers"].push_back(std::move(layer));
		return (int)b["layers"].size() - 1;
	}

	int AddState(OrderedJson& doc, int layer, const std::string& name, bool group, int parent, int after)
	{
		OrderedJson* states = MutableStates(doc, layer);
		if (!states) return -1;
		OrderedJson s = OrderedJson::object();
		s["id"] = ActorWorkspace::MakeId(name, Ids(states));
		s["name"] = name;
		if (parent >= 0 && parent < (int)states->size()) s["parent"] = Text((*states)[parent], "id");
		if (group) s["group"] = true;
		else s[kTaskFileKey] = kTodoTaskId; // D-05: a designer's new state is a wanted action until a Task exists
		// where: right after `after`'s block; under a group with nothing chosen = at the end of the group
		int at = (int)states->size();
		if (after >= 0 && after < (int)states->size()) at = SubtreeEnd(*states, after);
		else if (parent >= 0 && parent < (int)states->size()) at = SubtreeEnd(*states, parent);
		const std::string id = s["id"].get<std::string>();
		states->insert(states->begin() + at, std::move(s));
		OrderedJson& l = doc["behavior"]["layers"][layer];
		if (!group && Text(l, "initial").empty()) ActorFormat::Set(l, "initial", id, LayerOrder());
		return at;
	}

	int MoveState(OrderedJson& doc, int layer, int state, int direction)
	{
		OrderedJson* states = MutableStates(doc, layer);
		if (!states || state < 0 || state >= (int)states->size() || direction == 0) return -1;
		const std::string parent = Text((*states)[state], "parent");
		auto sibling = [&](int i) { return i >= 0 && i < (int)states->size() && Text((*states)[i], "parent") == parent; };
		int first, second; // two neighbouring blocks [first, second) and [second, end)
		if (direction < 0)
		{
			// walk back over the previous sibling's children; the parent group itself is the wall (first in its group)
			const int wall = parent.empty() ? -1 : IndexOf(*states, parent);
			int prev = state - 1;
			while (prev > wall && !sibling(prev)) --prev;
			if (prev <= wall) return -1;
			first = prev;
			second = state;
		}
		else
		{
			const int next = SubtreeEnd(*states, state);
			if (!sibling(next)) return -1;
			first = state;
			second = next;
		}
		const int end = SubtreeEnd(*states, second);
		OrderedJson moved = OrderedJson::array();
		for (int i = second; i < end; ++i) moved.push_back((*states)[i]);
		for (int i = first; i < second; ++i) moved.push_back((*states)[i]);
		for (int i = first; i < end; ++i) (*states)[i] = moved[i - first];
		// the moved state's new index: up = where the earlier block started; down = after the block it passed
		return direction < 0 ? first : first + (end - second);
	}

	int SetParent(OrderedJson& doc, int layer, int state, int parent)
	{
		OrderedJson* states = MutableStates(doc, layer);
		if (!states || state < 0 || state >= (int)states->size() || parent == state) return -1;
		if (parent >= 0 && (parent >= (int)states->size() || IsUnder(*states, parent, state))) return -1;
		const std::string parentId = parent >= 0 ? Text((*states)[parent], "id") : std::string();
		const int end = SubtreeEnd(*states, state);
		OrderedJson block = OrderedJson::array();
		for (int i = state; i < end; ++i) block.push_back((*states)[i]);
		SetStateKey(block[0], "parent", parentId.empty() ? OrderedJson() : OrderedJson(parentId));
		states->erase(states->begin() + state, states->begin() + end);
		const int newParent = parentId.empty() ? -1 : IndexOf(*states, parentId);
		const int at = newParent >= 0 ? SubtreeEnd(*states, newParent) : (int)states->size();
		states->insert(states->begin() + at, block.begin(), block.end());
		return at;
	}

	bool CanRemove(const OrderedJson& states, int state)
	{
		return state >= 0 && state < (int)states.size() && SubtreeEnd(states, state) == state + 1;
	}

	int RemoveState(OrderedJson& doc, int layer, int state)
	{
		OrderedJson* states = MutableStates(doc, layer);
		if (!states || !CanRemove(*states, state)) return -1;
		states->erase(states->begin() + state);
		return std::min(state, (int)states->size() - 1);
	}

	void SetStateKey(OrderedJson& state, const std::string& key, const OrderedJson& value)
	{
		if (value.is_null()) { if (state.is_object()) state.erase(key); return; }
		ActorFormat::Set(state, key, value, StateOrder());
	}

	void AddRow(OrderedJson& owner, const char* list, OrderedJson row)
	{
		if (!owner.contains(list) || !owner[list].is_array()) SetStateKey(owner, list, OrderedJson::array());
		owner[list].push_back(std::move(row));
	}

	RowKind KindOf(const OrderedJson& row)
	{
		if (!row.is_object()) return RowKind::Unknown;
		if (row.contains("input")) return RowKind::Input;
		if (row.contains("attribute")) return RowKind::Attribute;
		if (row.contains("effect")) return RowKind::Effect;
		if (row.contains("current")) return RowKind::Current;
		if (row.contains("event")) return RowKind::Event;
		if (row.contains("taskDone")) return RowKind::TaskDone;
		if (row.contains("mode")) return RowKind::Mode;
		return RowKind::Unknown;
	}

	std::string RowText(const OrderedJson& row, const Vocabulary& v)
	{
		const bool negate = row.is_object() && row.value("not", false);
		std::string t;
		switch (KindOf(row))
		{
		case RowKind::Input:
		{
			std::string is = Text(row, "is");
			t = v.NameOf(v.inputs, Text(row, "input")) + " " + (is.empty() ? "pressed" : is);
			break;
		}
		case RowKind::Attribute:
			t = v.NameOf(v.attributes, Text(row, "attribute")) + Compare(row, row.value("value", OrderedJson())) + Number(row.value("value", OrderedJson()));
			break;
		case RowKind::Effect:
			t = v.NameOf(v.effects, Text(row, "effect"));
			if (row.contains("stacks")) t += " stacks" + Compare(row, row["stacks"]) + Number(row["stacks"]);
			else t += " is on";
			break;
		case RowKind::Current:
			t = v.NameOf(v.params, Text(row, "current")) + Compare(row, row.value("value", OrderedJson())) + Number(row.value("value", OrderedJson()));
			break;
		case RowKind::Event: t = v.NameOf(v.events, Text(row, "event")) + " happened"; break;
		case RowKind::TaskDone: t = std::string(kTaskLabel) + " finished"; break;
		case RowKind::Mode: t = v.NameOf(v.modes, Text(row, "mode")) + " is " + v.NameOf(v.OptionsOf(Text(row, "mode")), Text(row, "is")); break;
		default: t = "(unreadable condition)"; break;
		}
		return negate ? "NOT " + t : t;
	}

	std::string ActionText(const OrderedJson& action, const Vocabulary& v, const OrderedJson& state)
	{
		const std::string what = Text(action, "do");
		if (what == "AddEffect") return "Add effect " + v.NameOf(v.effects, Text(action, "effect"));
		if (what == "RemoveEffect") return "Remove effect " + v.NameOf(v.effects, Text(action, "effect"));
		if (what == "Post") return "Send " + v.NameOf(v.events, Text(action, "event")) + (Text(action, "to") == "director" ? " to the Director" : " to itself");
		if (what == "Consume") return "Use up " + v.NameOf(v.events, Text(action, "event"));
		if (what == "SetParam") return "Set " + v.NameOf(v.params, Text(action, "param")) + " to " + Number(action.value("value", OrderedJson()));
		if (what == "ClearInputBuffer") return "Forget buffered buttons";
		(void)state;
		return "(unknown action \"" + what + "\")";
	}

	std::vector<std::string> Warnings(const OrderedJson& doc)
	{
		std::vector<std::string> out;
		const OrderedJson* layers = Layers(doc);
		if (!layers) return out;
		for (size_t l = 0; l < layers->size(); ++l)
		{
			const OrderedJson* states = States(doc, (int)l);
			if (!states) continue;
			for (const auto& s : *states)
				if (Text(s, kTaskFileKey) == kTodoTaskId)
				{
					std::string w = "would enter " + Text(s, "name") + " (" + kTodoTaskId + "): skipped until a programmer writes its " + kTaskLabel;
					const std::string note = Text(s, "todoNote");
					if (!note.empty()) w += ". Note: " + note;
					out.push_back(w);
				}
			// D-10: the file holds layers[], the game runs the first one only for now
			if (l > 0 && !states->empty())
				out.push_back("layer " + Text((*layers)[l], "name") + " is checked but not run yet (the game runs the first layer only)");
		}
		return out;
	}

	bool ProblemPlace(const std::string& problem, int& layer, int& state)
	{
		layer = state = -1;
		return sscanf_s(problem.c_str(), "behavior.layers[%d].states[%d]", &layer, &state) == 2;
	}

	std::string Readable(const std::string& problem, const OrderedJson& doc)
	{
		int layer = -1, state = -1;
		const bool inState = ProblemPlace(problem, layer, state);
		const OrderedJson* layers = Layers(doc);
		if (layer < 0 || !layers || layer >= (int)layers->size()) return problem; // not a behavior line: as the loader says it
		std::string place = Text((*layers)[layer], "name");
		size_t rest = problem.find(']') + 1; // after "layers[L]"
		if (inState)
		{
			const OrderedJson* states = States(doc, layer);
			if (states && state < (int)states->size()) place += " > " + Text((*states)[state], "name");
			rest = problem.find(']', rest) + 1;                          // after "states[S]"
			if (rest < problem.size() && problem[rest] == ' ') rest = problem.find(')', rest) + 1; // after " (id)"
		}
		// the list inside the state, in the inspector's words
		static const struct { const char* key; const char* words; const char* item; } kLists[] = {
			{ ".require[", "Enters when", "row" }, { ".exit[", "Ends when", "row" }, { ".leaveWhen[", "Can be left", "row" },
			{ ".onEnter[", "On enter", "action" }, { ".params[", "State values", "value" }, { ".when[", "When", "row" }, { ".do[", "Do", "action" } };
		while (rest < problem.size() && problem[rest] == '.')
		{
			int index = -1;
			bool matched = false;
			if (sscanf_s(problem.c_str() + rest, ".reactions[%d]", &index) == 1)
			{
				place += " > Reaction " + std::to_string(index + 1);
				matched = true;
			}
			else
				for (const auto& k : kLists)
					if (problem.compare(rest, strlen(k.key), k.key) == 0 && sscanf_s(problem.c_str() + rest + strlen(k.key), "%d", &index) == 1)
					{
						place += std::string(" > ") + k.words + ", " + k.item + " " + std::to_string(index + 1);
						matched = true;
						break;
					}
			if (!matched) break;
			rest = problem.find(']', rest) + 1;
		}
		const size_t colon = problem.find(':', rest);
		return place + (colon != std::string::npos ? problem.substr(colon) : ": " + problem);
	}

	bool Known(const OrderedJson& row, const Vocabulary& v)
	{
		auto has = [](const std::vector<Pick>& list, const std::string& id) { return std::any_of(list.begin(), list.end(), [&](const Pick& p) { return p.id == id; }); };
		switch (KindOf(row))
		{
		case RowKind::Input: return v.readInput && has(v.inputs, Text(row, "input"));
		case RowKind::Attribute: return has(v.attributes, Text(row, "attribute"));
		case RowKind::Effect: return has(v.effects, Text(row, "effect"));
		case RowKind::Current: return has(v.params, Text(row, "current"));
		case RowKind::Event: return has(v.events, Text(row, "event"));
		case RowKind::TaskDone: return true;
		case RowKind::Mode: return has(v.OptionsOf(Text(row, "mode")), Text(row, "is"));
		default: return false;
		}
	}
}
