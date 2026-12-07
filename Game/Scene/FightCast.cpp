#include "FightCast.h"
#include "StatusResolver.h"
#include "../Actor/Runtime/Task.h"
#include "../Actor/Runtime/Motion.h"
#include <algorithm>

void FightCast::Build(ID3D11Device* device, const std::vector<std::string>& externalEvents) { Run(device, externalEvents); }

void FightCast::Check(const std::vector<std::string>& externalEvents) { Run(nullptr, externalEvents); }

void FightCast::Run(ID3D11Device* device, const std::vector<std::string>& externalEvents)
{
	{
		static bool s_registered = false;
		if (!s_registered) { TaskRegistry::RegisterGameTasks(); MotionRegistry::RegisterGameMotions(); s_registered = true; }
	}
	ActorLoadContext ctx;
	ctx.externalEvents = externalEvents;
	ctx.startBehavior = false;
	std::vector<std::unique_ptr<ActorRuntime>> actors = LoadActorFolder(kActorsFolder, ctx, &refused);
	for (std::unique_ptr<ActorRuntime>& actor : actors)
	{
		if (actor->id == kEnemyActorId) { enemyActor = std::move(actor); continue; }
		RefusedActorFile verdict(actor->file);
		std::unique_ptr<ActorBody> body = std::make_unique<ActorBody>();
		if (body->Load(actor->file, verdict.problems))
		{
			if (device != nullptr) body->Init(device);
			else body->Assemble();
			body->AttachActor(actor.get());
			body->BindParts(verdict.problems);
			actor->behavior.BindTasks(verdict.problems);
		}
		if (!verdict.problems.empty())
		{
			LogRefusedActor(verdict);
			body.reset();
			refused.push_back(std::move(verdict));
			continue;
		}
		members.push_back({ std::move(actor), std::move(body) });
	}
	if (enemyActor != nullptr)
	{
		RefusedActorFile verdict(enemyActor->file);
		enemy = std::make_unique<ActorBody>();
		if (enemy->Load(enemyActor->file, verdict.problems))
		{
			enemy->AttachActor(enemyActor.get());
			enemy->BindParts(verdict.problems);
			enemyActor->behavior.BindTasks(verdict.problems);
		}
		if (!verdict.problems.empty())
		{
			LogRefusedActor(verdict);
			enemy.reset();
			refused.push_back(std::move(verdict));
		}
	}
	std::stable_sort(refused.begin(), refused.end(), [](const RefusedActorFile& a, const RefusedActorFile& b) { return a.file < b.file; });
}

std::vector<RefusedActorFile> FightCast::RefusedFiles()
{
	StatusResolver status;
	status.Load(kStatusPath);
	FightCast cast;
	cast.Check(status.VerdictEventIds());
	return std::move(cast.refused);
}
