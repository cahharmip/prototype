#include "../Runtime/Task.h"

// The registry's one list. S2a: the base architecture has zero states (D-34), so it is empty on purpose.
// Each state branch adds exactly one line here, e.g.:  TaskRegistry::Register("Strike", &MakeStrikeTask);
void TaskRegistry::RegisterGameTasks()
{
}
