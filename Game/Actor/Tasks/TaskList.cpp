#include "../Runtime/Task.h"

// The registry's one list. S2a: the base architecture has zero states (D-34), so it is empty on purpose.
// Each state branch adds exactly ONE line here: the factory its Task file defines, declared in place, then registered:
//     { std::unique_ptr<Task> MakeStrikeTask(); TaskRegistry::Register("Strike", &MakeStrikeTask); }
// (no shared header to edit: a new Task file in this folder is compiled by the project's Tasks\*.cpp wildcard)
void TaskRegistry::RegisterGameTasks()
{
	{ std::unique_ptr<Task> MakeIdleTask(); TaskRegistry::Register("Idle", &MakeIdleTask); }
	{ std::unique_ptr<Task> MakeLocomotionTask(); TaskRegistry::Register("Locomotion", &MakeLocomotionTask); }
	{ std::unique_ptr<Task> MakeHurtTask(); TaskRegistry::Register("Hurt", &MakeHurtTask); }
	{ std::unique_ptr<Task> MakeDeathTask(); TaskRegistry::Register("Death", &MakeDeathTask); }
	{ std::unique_ptr<Task> MakeStrikeTask(); TaskRegistry::Register("Strike", &MakeStrikeTask); }
	{ std::unique_ptr<Task> MakeDodgeTask(); TaskRegistry::Register("Dodge", &MakeDodgeTask); }
	{ std::unique_ptr<Task> MakeCounterTask(); TaskRegistry::Register("Counter", &MakeCounterTask); }
	{ std::unique_ptr<Task> MakeFuryStrikeTask(); TaskRegistry::Register("FuryStrike", &MakeFuryStrikeTask); }
	{ std::unique_ptr<Task> MakePoseTask(); TaskRegistry::Register("Pose", &MakePoseTask); }
}
