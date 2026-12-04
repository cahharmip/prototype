#pragma once

class DataReader;
struct CutsceneStage;

// One bar of a cutscene: something that happens when its beat starts. A bar that takes time (a fall) runs every tick
// after that until it says it is done. A kind is its own class plus one line in CutsceneBars::Make.
class ICutsceneBar
{
public:
	virtual ~ICutsceneBar() = default;
	// its numbers and names from the file; false = it can't play (already warned): it is left out of the cutscene
	virtual bool Read(DataReader& bar) = 0;
	virtual void Start(CutsceneStage& stage) = 0;
	// every tick after its start while its beat lasts; true = done (a bar that happens at once is done at once)
	virtual bool Update(CutsceneStage& stage, float deltaTime) { (void)stage; (void)deltaTime; return true; }
	// a skip passed it before it played: what it would have left behind (a placement: its position); most leave nothing
	virtual void Settle(CutsceneStage& stage) { (void)stage; }
};
