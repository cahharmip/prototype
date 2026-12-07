#pragma once
#include "../../Engine/Core/VfxLibrary.h"
#include <string>
#include <vector>

class GameObject;

class BodyAura
{
public:
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }
	bool Load(const std::string& path);
	bool HasProfile(const std::string& id) const { return Find(id) >= 0; }

	void Show(const std::string& profile, GameObject* body, int level);
	void Update();
	void Reset();

private:
	struct Level { float scale = 1.0f, brightness = 1.0f, rate = 1.0f, trail = 1.0f; };
	struct Profile
	{
		std::string id, name, effect;
		float height = 0.0f;
		std::vector<Level> levels;
	};
	struct Running { int profile = -1; GameObject* body = nullptr; int handle = 0; int level = 0; };

	int Find(const std::string& id) const;
	VfxContext ContextFor(const Running& r) const;

	VfxLibrary* m_vfx = nullptr;
	std::vector<Profile> m_profiles;
	std::vector<Running> m_running;
};
