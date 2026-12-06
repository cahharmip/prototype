#include "JsonFields.h"
#include "EditorStyle.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace
{
	constexpr float kKeyWidth = 170.0f;
	constexpr float kFieldWidth = 160.0f;

	std::unordered_map<ImGuiID, double> g_numberDrafts;
	std::unordered_map<ImGuiID, std::string> g_textDrafts;

	// whole values stay whole in the file ("3", not "3.0"), as everywhere else in the editor
	OrderedJson NumberValue(double number)
	{
		if (std::fabs(number) < 1e9 && number == std::floor(number)) return OrderedJson((long long)number);
		return OrderedJson(number);
	}

	bool IsNumberList(const OrderedJson& value)
	{
		if (!value.is_array() || value.size() < 2 || value.size() > 4) return false;
		return std::all_of(value.begin(), value.end(), [](const OrderedJson& item) { return item.is_number(); });
	}

	bool EditNumber(const char* id, double value, double& out, float width = kFieldWidth)
	{
		const ImGuiID key = ImGui::GetID(id);
		auto draft = g_numberDrafts.find(key);
		if (draft == g_numberDrafts.end()) draft = g_numberDrafts.emplace(key, value).first;
		ImGui::SetNextItemWidth(width);
		ImGui::InputDouble(id, &draft->second, 0.0, 0.0, "%g");
		const bool commit = ImGui::IsItemDeactivatedAfterEdit();
		if (commit) out = draft->second;
		if (!ImGui::IsItemActive()) g_numberDrafts.erase(key); // the next frame shows the document again
		return commit && out != value;
	}

	bool EditText(const char* id, const std::string& value, std::string& out)
	{
		const ImGuiID key = ImGui::GetID(id);
		auto draft = g_textDrafts.find(key);
		if (draft == g_textDrafts.end()) draft = g_textDrafts.emplace(key, value).first;
		char buffer[256];
		strncpy_s(buffer, draft->second.c_str(), _TRUNCATE);
		ImGui::SetNextItemWidth(kFieldWidth);
		if (ImGui::InputText(id, buffer, sizeof(buffer))) draft->second = buffer;
		const bool commit = ImGui::IsItemDeactivatedAfterEdit();
		if (commit) out = draft->second;
		if (!ImGui::IsItemActive()) g_textDrafts.erase(key);
		return commit && out != value;
	}

	void DrawObject(const OrderedJson& object, const JsonFields::Edit& edit, const JsonFields::Path& at, const std::vector<std::string>& skip)
	{
		for (auto entry = object.begin(); entry != object.end(); ++entry)
		{
			const std::string& key = entry.key();
			if (at.empty() && std::find(skip.begin(), skip.end(), key) != skip.end()) continue;
			const OrderedJson& value = entry.value();
			JsonFields::Path path = at;
			path.push_back(key);
			ImGui::PushID(key.c_str());
			if (value.is_object())
			{
				if (ImGui::TreeNodeEx(key.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
				{
					DrawObject(value, edit, path, skip);
					ImGui::TreePop();
				}
				ImGui::PopID();
				continue;
			}
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(key.c_str());
			ImGui::SameLine(kKeyWidth + ImGui::GetCursorStartPos().x + ImGui::GetStyle().IndentSpacing * (float)at.size());
			if (value.is_boolean())
			{
				bool on = value.get<bool>();
				if (ImGui::Checkbox("##value", &on)) edit(path, OrderedJson(on));
			}
			else if (value.is_number())
			{
				double number = 0.0;
				if (EditNumber("##value", value.get<double>(), number)) edit(path, NumberValue(number));
			}
			else if (value.is_string())
			{
				std::string text;
				if (EditText("##value", value.get<std::string>(), text)) edit(path, OrderedJson(text));
			}
			else if (IsNumberList(value))
			{
				OrderedJson list = value;
				bool changed = false;
				for (size_t i = 0; i < value.size(); ++i)
				{
					ImGui::PushID((int)i);
					if (i > 0) ImGui::SameLine();
					double number = 0.0;
					if (EditNumber("##item", value[i].get<double>(), number, kFieldWidth / 2.0f)) { list[i] = NumberValue(number); changed = true; }
					ImGui::PopID();
				}
				if (changed) edit(path, list);
			}
			else ImGui::TextDisabled(value.is_array() ? "a list of %d entries (edit the file)" : "(edit the file)", (int)value.size());
			ImGui::PopID();
		}
	}
}

void JsonFields::Draw(const char* id, const OrderedJson& object, const Edit& edit, const std::vector<std::string>& skip)
{
	if (!object.is_object()) return;
	ImGui::PushID(id);
	DrawObject(object, edit, {}, skip);
	ImGui::PopID();
}

void JsonFields::SetAt(OrderedJson& root, const Path& path, const OrderedJson& value)
{
	OrderedJson* at = &root;
	for (size_t i = 0; i + 1 < path.size(); ++i) at = &(*at)[path[i]];
	if (!path.empty()) (*at)[path.back()] = value; // an existing key keeps its place in an ordered object
}
