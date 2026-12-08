#include "ActorPicker.h"
#include "../Engine/Library/imgui/imgui.h"

bool ActorPicker(const char* id, const ActorWorkspace& workspace, float width, std::string& chosen)
{
	const int selected = workspace.GetSelected();
	bool picked = false;
	ImGui::SetNextItemWidth(width);
	if (ImGui::BeginCombo(id, selected >= 0 ? workspace.At(selected).GetName().c_str() : workspace.GetCount() > 0 ? "(select an actor)" : "(no actors)"))
	{
		if (workspace.GetCount() == 0) ImGui::TextDisabled("%s", "nothing to choose yet");
		for (int i = 0; i < workspace.GetCount(); ++i)
		{
			const ActorDocument& d = workspace.At(i);
			ImGui::PushID(i);
			if (ImGui::Selectable((d.GetName() + (d.dirty ? "  *" : "")).c_str(), i == selected) && i != selected)
			{
				chosen = d.GetId();
				picked = true;
			}
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("ID: %s", d.GetId().c_str());
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	return picked;
}
