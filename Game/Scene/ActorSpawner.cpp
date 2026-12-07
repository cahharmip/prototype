#include "ActorSpawner.h"
#include "StatusResolver.h"
#include "../Actor/Runtime/Task.h"
#include "../Actor/Runtime/Motion.h"
#include <algorithm>

void ActorSpawner::Build(ID3D11Device* device, const std::vector<std::string>& externalSignals) { Run(device, externalSignals); }

void ActorSpawner::Check(const std::vector<std::string>& externalSignals) { Run(nullptr, externalSignals); }

void ActorSpawner::Run(ID3D11Device* device, const std::vector<std::string>& externalSignals)
{
	{
		static bool s_registered = false;
		if (!s_registered) { TaskRegistry::RegisterGameTasks(); MotionRegistry::RegisterGameMotions(); s_registered = true; }
	}
	ActorLoadContext ctx;
	ctx.externalSignals = externalSignals;
	ctx.startBehavior = false;
	std::vector<std::unique_ptr<ActorRuntime>> actors = LoadActorFolder(kActorsFolder, ctx, &refused);
	for (std::unique_ptr<ActorRuntime>& actor : actors)
	{
		if (actor->id == kEnemyActorId) { enemyActor = std::move(actor); continue; }
		RefusedActorFile refusal(actor->file);
		std::unique_ptr<ActorBody> body = std::make_unique<ActorBody>();
		if (body->Load(actor->file, refusal.problems))
		{
			if (device != nullptr) body->Init(device);
			else body->Assemble();
			body->AttachActor(actor.get());
			body->BindParts(refusal.problems);
			actor->behavior.BindTasks(refusal.problems);
		}
		if (!refusal.problems.empty())
		{
			LogRefusedActor(refusal);
			body.reset();
			refused.push_back(std::move(refusal));
			continue;
		}
		members.push_back({ std::move(actor), std::move(body) });
	}
	if (enemyActor != nullptr)
	{
		RefusedActorFile refusal(enemyActor->file);
		enemy = std::make_unique<ActorBody>();
		if (enemy->Load(enemyActor->file, refusal.problems))
		{
			enemy->AttachActor(enemyActor.get());
			enemy->BindParts(refusal.problems);
			enemyActor->behavior.BindTasks(refusal.problems);
		}
		if (!refusal.problems.empty())
		{
			LogRefusedActor(refusal);
			enemy.reset();
			refused.push_back(std::move(refusal));
		}
	}
	std::stable_sort(refused.begin(), refused.end(), [](const RefusedActorFile& a, const RefusedActorFile& b) { return a.file < b.file; });
}

std::vector<RefusedActorFile> ActorSpawner::RefusedFiles()
{
	StatusResolver status;
	status.Load(kStatusPath);
	ActorSpawner spawner;
	spawner.Check(status.DamageSignalIds());
	return std::move(spawner.refused);
}
