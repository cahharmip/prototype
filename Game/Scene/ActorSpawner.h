#pragma once
#include "../Actor/Runtime/ActorFile.h"
#include "../Actor/Body/ActorBody.h"
#include <d3d11.h>
#include <memory>
#include <string>
#include <vector>

struct ActorSpawner
{
	static constexpr const char* kActorsFolder = "Game/Assets/Actors/";
	static constexpr const char* kStatusPath = "Game/Assets/Tuning/status.json";
	static constexpr const char* kEnemyActorId = "enemy";

	struct Member
	{
		std::unique_ptr<ActorRuntime> actor;
		std::unique_ptr<ActorBody> body;
	};
	std::vector<Member> members;
	std::unique_ptr<ActorRuntime> enemyActor;
	std::unique_ptr<ActorBody> enemy;
	std::vector<RefusedActorFile> refused;

	void Build(ID3D11Device* device, const std::vector<std::string>& externalSignals);
	void Check(const std::vector<std::string>& externalSignals);
	static std::vector<RefusedActorFile> RefusedFiles();

private:
	void Run(ID3D11Device* device, const std::vector<std::string>& externalSignals);
};
