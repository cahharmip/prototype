#pragma once
#include "../Actor/Runtime/ActorFile.h"
#include "../Actor/Body/ActorBody.h"
#include "../GameObject/Enemy.h"
#include <d3d11.h>
#include <memory>
#include <string>
#include <vector>

// The fight's actors, read from the actor folder and checked the one way the fight checks them: the actor loader, the
// body section, the names its Tasks give that body and, for the actor whose body is still the C++ Enemy, the enemy's
// own load check. The fight builds on what passes; the title runs the same checks without the GPU work (RefusedFiles),
// so the list it shows comes from the fight's own code and cannot disagree with what the fight will run.
struct FightCast
{
	static constexpr const char* kActorsFolder = "Game/Assets/Actors/";
	static constexpr const char* kStatusPath = "Game/Assets/Tuning/status.json"; // its verdict events are what actor rows may wait for
	static constexpr const char* kEnemyActorId = "enemy"; // the actor whose body is the C++ Enemy (its states + brain)

	struct Member
	{
		std::unique_ptr<ActorRuntime> actor; // its behavior not started yet
		std::unique_ptr<ActorBody> body;     // built (Init, or only Assemble when checked), the actor attached, its Tasks bound; not placed
	};
	std::vector<Member> members;              // folder order, without the enemy actor
	std::unique_ptr<ActorRuntime> enemyActor; // null = no enemy actor file loaded
	std::unique_ptr<Enemy> enemy;             // loaded, not Init; null when its load check refused it
	std::vector<RefusedActorFile> refused;    // every refused file, by file name; this cast logged each of them

	// the fight's build: bodies ready to draw
	void Build(ID3D11Device* device, const std::vector<std::string>& externalEvents);
	// the same checks with no GPU work: bodies only assembled (colliders, skeleton, clips) for the Tasks' names. The
	// model and clip files are still loaded (CPU, kept in the resource cache): a file that fails to load is a refusal
	void Check(const std::vector<std::string>& externalEvents);
	// the files the fight would refuse right now (Check with the fight's status file). Each is logged here as well as
	// when the fight starts, so the log holds what the title showed.
	static std::vector<RefusedActorFile> RefusedFiles();

private:
	void Run(ID3D11Device* device, const std::vector<std::string>& externalEvents); // device null = Check
};
