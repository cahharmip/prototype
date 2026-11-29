#pragma once
#include "ActorDocument.h"

// The actor box the tabs share: every actor in the workspace by its display name ("*" = unsaved changes), the
// workspace's selected one shown. Returns true with `chosen` = the picked actor's id; the tab then selects it for the
// whole editor (its SelectActor), so a pick and a programmatic switch take the same path.
bool ActorPicker(const char* id, const ActorWorkspace& workspace, float width, std::string& chosen);
