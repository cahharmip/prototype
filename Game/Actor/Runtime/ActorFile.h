#pragma once
#include "Actor.h"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct ActorLoadContext
{
	std::vector<std::string> externalSignals;
	bool startBehavior = true;
};

std::unique_ptr<ActorRuntime> LoadActorText(const std::string& text, const std::string& fileLabel, const ActorLoadContext& ctx,
	std::vector<std::string>& problems);
std::unique_ptr<ActorRuntime> LoadActorFile(const std::string& path, const ActorLoadContext& ctx, std::vector<std::string>& problems);

struct RefusedActorFile
{
	explicit RefusedActorFile(const std::filesystem::path& path);
	std::string file;
	std::vector<std::string> problems;
	std::string Heading() const;
};
void LogRefusedActor(const RefusedActorFile& refused);

std::vector<std::unique_ptr<ActorRuntime>> LoadActorFolder(const std::string& folder, const ActorLoadContext& ctx,
	std::vector<RefusedActorFile>* refused = nullptr);
