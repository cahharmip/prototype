#pragma once
#include "../../../Engine/Component/Component.h"
#include "../../Timeline/AttackHits.h"
#include "../../Timeline/EnemyAttackEvents.h"
#include "../../Timeline/EnemyAttackTest.h"
#include "../../Timeline/TimelineFile.h"
#include <filesystem>
#include <string>
#include <vector>

class TimelinePlaylist;

class AttackSet : public Component
{
public:
	static std::vector<std::string> NamesOf(const std::string& actorId, const std::vector<std::string>& stateTimelines);

	void Load(const std::string& actorId, const std::vector<std::string>& names, const TimelineFile::Bindings& bindings,
		TimelinePlaylist& playlist, const EnemyAttackEvents::Post& post);
	const std::vector<std::string>& GetNames() const { return m_names; }
	const std::vector<std::string>& GetRefused() const { return m_refused; }
	const EnemyAttackEvents::Names& GetStepNames() const { return m_stepNames; }

	void UseReloaded(const std::string& name);
	void Update(float deltaTime) override;
	std::string CycleRepeat();
	int GetRepeatKey() const { return m_test.repeatKey; }

private:
	struct AttackFile
	{
		std::string path;
		std::filesystem::file_time_type stamp{};
		TimelineFile::Doc doc;
		Timeline* reloaded = nullptr;
		TimelineFile::Doc reloadedDoc;
	};
	void Reload(size_t index);

	std::string m_actorId;
	std::vector<std::string> m_names;
	std::vector<std::string> m_refused;
	std::vector<AttackFile> m_files;
	std::vector<AttackHits::Attack> m_attacks;
	EnemyAttackEvents::Names m_stepNames;
	EnemyAttackEvents::Post m_post;
	TimelineFile::Bindings m_bindings;
	TimelinePlaylist* m_playlist = nullptr;
	EnemyAttackTest::Tuning m_test;
	int m_fileCheckTick = 0;
	int m_repeat = -1;
};
