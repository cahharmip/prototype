#include "ActorDocument.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace
{
	// a one-line form is used up to this width (the file stays readable in a diff without long lines)
	constexpr size_t kInlineWidth = 100;
	// undo snapshots kept (the documents are small; the cap only keeps a long session's memory flat)
	constexpr size_t kMaxUndo = 200;

	bool IsScalar(const OrderedJson& j) { return !j.is_object() && !j.is_array(); }

	// scalars, or a list / object of scalars (an offset [x, y, z], a row { "input": "attack", "is": "pressed" })
	bool IsFlat(const OrderedJson& j)
	{
		if (IsScalar(j)) return true;
		for (const auto& child : j) if (!IsScalar(child)) return false;
		return true;
	}

	std::string Scalar(const OrderedJson& j) { return j.dump(-1, ' ', false, OrderedJson::error_handler_t::replace); }

	std::string Inline(const OrderedJson& j)
	{
		if (IsScalar(j)) return Scalar(j);
		if (j.empty()) return j.is_object() ? "{}" : "[]";
		std::string out = j.is_object() ? "{ " : "[";
		bool first = true;
		for (auto it = j.begin(); it != j.end(); ++it)
		{
			if (!first) out += ", ";
			first = false;
			if (j.is_object()) out += Scalar(OrderedJson(it.key())) + ": ";
			out += Inline(*it);
		}
		out += j.is_object() ? " }" : "]";
		return out;
	}

	// a list / object of flat children whose one-line form is short: one line too
	bool FitsInline(const OrderedJson& j, size_t indent)
	{
		if (IsScalar(j) || j.empty()) return true;
		for (const auto& child : j) if (!IsFlat(child)) return false;
		return indent + Inline(j).size() <= kInlineWidth;
	}

	void WriteValue(const OrderedJson& j, size_t indent, std::string& out)
	{
		if (FitsInline(j, indent)) { out += Inline(j); return; }
		const std::string pad(indent + 2, ' ');
		out += j.is_object() ? "{\n" : "[\n";
		size_t i = 0;
		for (auto it = j.begin(); it != j.end(); ++it, ++i)
		{
			out += pad;
			if (j.is_object()) out += Scalar(OrderedJson(it.key())) + ": ";
			WriteValue(*it, indent + 2, out);
			out += i + 1 < j.size() ? ",\n" : "\n";
		}
		out += std::string(indent, ' ') + (j.is_object() ? "}" : "]");
	}

	std::string ReadAll(const std::string& path, bool& ok)
	{
		std::ifstream f(path, std::ios::binary);
		ok = (bool)f;
		std::stringstream ss;
		ss << f.rdbuf();
		return ss.str();
	}

	bool FileExists(const std::string& path)
	{
		std::error_code ec;
		return !path.empty() && std::filesystem::is_regular_file(path, ec);
	}

	bool EndsWith(const std::string& s, const char* tail)
	{
		const size_t n = strlen(tail);
		return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
	}

	// one list of {id, name, ...} entries: an object each, unique non-empty ids, a name
	void CheckEntries(const OrderedJson& doc, const char* key, std::vector<std::string>& problems,
		const std::function<void(const OrderedJson&, const std::string&)>& each)
	{
		auto it = doc.find(key);
		if (it == doc.end()) return;
		if (!it->is_array()) { problems.push_back(std::string(key) + ": must be a list"); return; }
		std::set<std::string> ids;
		for (size_t i = 0; i < it->size(); ++i)
		{
			const OrderedJson& e = (*it)[i];
			const std::string where = std::string(key) + "[" + std::to_string(i) + "]";
			if (!e.is_object()) { problems.push_back(where + ": must be an object"); continue; }
			const std::string id = e.value("id", std::string());
			if (id.empty()) problems.push_back(where + ": \"id\" is missing");
			else if (!ids.insert(id).second) problems.push_back(where + ": id \"" + id + "\" is used twice");
			if (e.value("name", std::string()).empty()) problems.push_back(where + ": \"name\" is missing");
			each(e, where + (id.empty() ? "" : " (" + id + ")"));
		}
	}
}

namespace ActorFormat
{
	const std::vector<std::string>& TopLevelOrder()
	{
		static const std::vector<std::string> order = { "version", "id", "name", "model", "animations", "timelines",
			"attributes", "effects", "colliders", "inputActions", "events", "behavior" };
		return order;
	}

	const std::vector<std::string>& EntryOrder(const std::string& list)
	{
		static const std::vector<std::string> model = { "file", "material", "scale" };
		static const std::vector<std::string> named = { "id", "name", "file" };
		static const std::vector<std::string> attributes = { "id", "name", "base", "min", "max" };
		static const std::vector<std::string> effects = { "id", "name", "tag", "durationFrames", "clock", "maxStacks", "modifiers" };
		static const std::vector<std::string> modifiers = { "attribute", "op", "amount" };
		static const std::vector<std::string> colliders = { "id", "name", "bone", "shape", "radius", "halfHeight", "offset" };
		if (list == "model") return model;
		if (list == "attributes") return attributes;
		if (list == "effects") return effects;
		if (list == "modifiers") return modifiers;
		if (list == "colliders") return colliders;
		return named;
	}

	void Set(OrderedJson& object, const std::string& key, OrderedJson value, const std::vector<std::string>& order)
	{
		if (!object.is_object()) object = OrderedJson::object();
		if (auto it = object.find(key); it != object.end()) { *it = std::move(value); return; }
		auto rank = [&](const std::string& k) { auto at = std::find(order.begin(), order.end(), k); return at == order.end() ? -1 : (int)(at - order.begin()); };
		const int mine = rank(key);
		// before the first known key that comes after it in the canonical order; unknown keys keep their place
		OrderedJson rebuilt = OrderedJson::object();
		bool placed = mine < 0;
		for (auto it = object.begin(); it != object.end(); ++it)
		{
			if (!placed && rank(it.key()) > mine) { rebuilt[key] = value; placed = true; }
			rebuilt[it.key()] = *it;
		}
		if (!placed || mine < 0) rebuilt[key] = std::move(value);
		object = std::move(rebuilt);
	}

	std::string Write(const OrderedJson& doc)
	{
		std::string out;
		WriteValue(doc, 0, out);
		out += "\n";
		return out;
	}
}

std::string ActorDocument::Id() const
{
	if (doc.is_object() && doc.contains("id") && doc["id"].is_string()) return doc["id"].get<std::string>();
	return std::filesystem::path(path).filename().string(); // a refused file still needs a row in the list
}

std::string ActorDocument::Name() const
{
	if (doc.is_object() && doc.contains("name") && doc["name"].is_string()) return doc["name"].get<std::string>();
	return "(cannot read)";
}

std::string ActorWorkspace::MakeId(const std::string& name, const std::vector<std::string>& taken)
{
	std::string base;
	for (unsigned char c : name)
	{
		if (std::isalnum(c)) base += (char)std::tolower(c);
		else if (!base.empty() && base.back() != '_') base += '_';
	}
	while (!base.empty() && base.back() == '_') base.pop_back();
	if (base.empty()) base = "entry";
	std::string id = base;
	for (int n = 2; std::find(taken.begin(), taken.end(), id) != taken.end(); ++n) id = base + "_" + std::to_string(n);
	return id;
}

std::vector<std::string> ActorWorkspace::Validate(const OrderedJson& doc, const std::string& label) const
{
	std::vector<std::string> problems;
	// 1. the game's own loader, on exactly the text Save would write
	LoadActorText(ActorFormat::Write(doc), label, m_context, problems);
	if (!doc.is_object()) return problems;

	// 2. the sections the editor owns (the game does not read them yet)
	std::string modelFile;
	if (auto m = doc.find("model"); m != doc.end())
	{
		if (!m->is_object()) problems.push_back("model: must be an object { file, material, scale }");
		else
		{
			modelFile = m->value("file", std::string());
			if (modelFile.empty()) problems.push_back("model: no model file is selected");
			else if (!EndsWith(modelFile, ".model")) problems.push_back("model: \"" + modelFile + "\" is not a .model file (the game loads only .model, D-32)");
			else if (!FileExists(modelFile)) problems.push_back("model: the file \"" + modelFile + "\" does not exist");
			const std::string material = m->value("material", std::string());
			if (!material.empty() && !FileExists(material)) problems.push_back("model: the material \"" + material + "\" does not exist");
			if (m->contains("scale") && (!(*m)["scale"].is_number() || (*m)["scale"].get<double>() <= 0.0))
				problems.push_back("model: \"scale\" must be a number above 0");
		}
	}
	CheckEntries(doc, "animations", problems, [&](const OrderedJson& e, const std::string& where)
		{
			const std::string file = e.value("file", std::string());
			if (file.empty()) problems.push_back(where + ": no clip file");
			else if (!EndsWith(file, ".anim")) problems.push_back(where + ": \"" + file + "\" is not an .anim clip");
			else if (!FileExists(file)) problems.push_back(where + ": the clip \"" + file + "\" does not exist");
		});
	CheckEntries(doc, "timelines", problems, [](const OrderedJson&, const std::string&) {});
	const std::vector<std::string> bones = (m_bones && FileExists(modelFile)) ? m_bones(modelFile) : std::vector<std::string>();
	CheckEntries(doc, "colliders", problems, [&](const OrderedJson& e, const std::string& where)
		{
			const std::string shape = e.value("shape", std::string());
			if (shape != "capsule" && shape != "sphere") problems.push_back(where + ": \"shape\" must be capsule / sphere");
			const std::string bone = e.value("bone", std::string());
			if (bone.empty()) problems.push_back(where + ": no bone");
			else if (!bones.empty() && std::find(bones.begin(), bones.end(), bone) == bones.end())
				problems.push_back(where + ": the model has no bone \"" + bone + "\"");
			if (!e.contains("radius") || !e["radius"].is_number() || e["radius"].get<double>() <= 0.0)
				problems.push_back(where + ": \"radius\" must be a number above 0");
			if (shape == "capsule" && (!e.contains("halfHeight") || !e["halfHeight"].is_number() || e["halfHeight"].get<double>() < 0.0))
				problems.push_back(where + ": a capsule needs \"halfHeight\" >= 0");
			if (e.contains("offset"))
			{
				const OrderedJson& o = e["offset"];
				if (!o.is_array() || o.size() != 3 || !o[0].is_number() || !o[1].is_number() || !o[2].is_number())
					problems.push_back(where + ": \"offset\" must be [x, y, z]");
			}
		});
	return problems;
}

void ActorWorkspace::Refresh(ActorDocument& d) const
{
	if (d.refused) { d.dirty = false; return; } // its verdict is the one it was refused with
	d.problems = Validate(d.doc, d.path);
	d.dirty = ActorFormat::Write(d.doc) != d.savedText;
}

bool ActorWorkspace::LoadOne(const std::string& path, ActorDocument& out) const
{
	out = ActorDocument{};
	out.path = path;
	bool ok = false;
	out.diskText = ReadAll(path, ok);
	if (!ok) { out.refused = true; out.problems = { "cannot open the file" }; return false; }
	OrderedJson j = OrderedJson::parse(out.diskText, nullptr, false);
	if (j.is_discarded()) { out.refused = true; out.problems = { "not valid JSON (check commas and brackets)" }; return false; }
	out.doc = std::move(j);
	out.savedText = ActorFormat::Write(out.doc);
	out.problems = Validate(out.doc, path);
	out.refused = !out.problems.empty(); // Q-13: the game would refuse it, so the editor does too
	out.dirty = false;
	return !out.refused;
}

void ActorWorkspace::LoadFolder(const std::string& folder)
{
	m_folder = folder;
	m_docs.clear();
	m_undo.clear();
	std::error_code ec;
	std::vector<std::filesystem::path> files;
	if (std::filesystem::is_directory(folder, ec))
		for (const auto& entry : std::filesystem::directory_iterator(folder, ec))
			if (entry.is_regular_file() && EndsWith(entry.path().filename().string(), ".actor.json")) files.push_back(entry.path());
	std::sort(files.begin(), files.end()); // the game's order (LoadActorFolder sorts the same way)
	for (const auto& p : files)
	{
		ActorDocument d;
		LoadOne(p.generic_string(), d);
		m_docs.push_back(std::move(d));
	}
	// two files with one id: both are refused (a reference by id would be ambiguous)
	for (size_t i = 0; i < m_docs.size(); ++i)
		for (size_t k = 0; k < m_docs.size(); ++k)
			if (i != k && !m_docs[i].doc.is_null() && m_docs[i].Id() == m_docs[k].Id())
			{
				m_docs[i].refused = true;
				m_docs[i].problems.push_back("id \"" + m_docs[i].Id() + "\" is also used by " + m_docs[k].path);
			}
}

int ActorWorkspace::Find(const std::string& id) const
{
	for (size_t i = 0; i < m_docs.size(); ++i) if (m_docs[i].Id() == id) return (int)i;
	return -1;
}

void ActorWorkspace::Edit(int actor, const std::function<void(OrderedJson&)>& change)
{
	if (actor < 0 || actor >= (int)m_docs.size() || m_docs[actor].refused) return;
	m_undo.push_back(m_docs);
	if (m_undo.size() > kMaxUndo) m_undo.erase(m_undo.begin());
	change(m_docs[actor].doc);
	Refresh(m_docs[actor]);
}

void ActorWorkspace::Undo()
{
	if (m_undo.empty()) return;
	m_docs = std::move(m_undo.back());
	m_undo.pop_back();
	for (ActorDocument& d : m_docs) Refresh(d); // a save in between changed savedText: dirty follows the disk
}

int ActorWorkspace::AddActor(const std::string& displayName)
{
	std::vector<std::string> taken;
	for (const ActorDocument& d : m_docs) taken.push_back(d.Id());
	const std::string id = MakeId(displayName, taken);
	m_undo.push_back(m_docs);
	ActorDocument d;
	d.path = m_folder + id + ".actor.json";
	// the smallest file the game loads: no attributes, no actions, an empty behavior (D-34 starts from zero too)
	d.doc = OrderedJson::object();
	d.doc["version"] = 1;
	d.doc["id"] = id;
	d.doc["name"] = displayName;
	d.doc["attributes"] = OrderedJson::array();
	d.doc["effects"] = OrderedJson::array();
	d.doc["inputActions"] = OrderedJson::array();
	d.doc["events"] = OrderedJson::array();
	d.doc["behavior"] = OrderedJson{ { "isReadInput", false }, { "layers", OrderedJson::array() } };
	Refresh(d);
	m_docs.push_back(std::move(d));
	return (int)m_docs.size() - 1;
}

bool ActorWorkspace::AnyDirty() const { return DirtyCount() > 0; }

int ActorWorkspace::DirtyCount() const
{
	int n = 0;
	for (const ActorDocument& d : m_docs) n += d.dirty ? 1 : 0;
	return n;
}

bool ActorWorkspace::SaveAll(std::string& message)
{
	int problems = 0;
	std::string list;
	for (ActorDocument& d : m_docs)
	{
		if (!d.dirty) continue;
		Refresh(d);
		if (d.problems.empty()) continue;
		problems += (int)d.problems.size();
		list += "\n" + d.Name() + " (" + d.path + "):";
		for (const std::string& p : d.problems) list += "\n  - " + p;
	}
	if (problems > 0)
	{
		message = "Not saved: " + std::to_string(problems) + " problem" + (problems == 1 ? "" : "s") + " (the game would refuse these files)." + list;
		return false;
	}
	std::error_code ec;
	std::filesystem::create_directories(m_folder, ec);
	int saved = 0;
	for (ActorDocument& d : m_docs)
	{
		if (!d.dirty) continue;
		const std::string text = ActorFormat::Write(d.doc);
		std::ofstream out(d.path, std::ios::binary); // binary: "\n" stays "\n" (the same bytes on every machine)
		out << text;
		if (!out) { message = "Could not write " + d.path; return false; }
		d.diskText = d.savedText = text;
		d.dirty = false;
		++saved;
	}
	message = saved == 0 ? "Nothing to save" : "Saved " + std::to_string(saved) + " actor" + (saved == 1 ? "" : "s");
	return true;
}
