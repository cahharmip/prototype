#include "../Runtime/Task.h"

// The registry's one list. S2a: the base architecture has zero states (D-34), so it is empty on purpose.
// Each state branch adds exactly ONE line here: the factory its Task file defines, declared in place, then registered:
//     { std::unique_ptr<Task> MakeStrikeTask(); TaskRegistry::Register("Strike", &MakeStrikeTask); }
// (no shared header to edit: a new Task file in this folder is compiled by the project's Tasks\*.cpp wildcard)
void TaskRegistry::RegisterGameTasks()
{
}
