#pragma once

class DataReader;
struct CutsceneStage;

class ICutsceneBar
{
public:
	virtual ~ICutsceneBar() = default;
	virtual bool Read(DataReader& bar) = 0;
	virtual void Start(CutsceneStage& stage) = 0;
	virtual bool Update(CutsceneStage& stage, float deltaTime) { (void)stage; (void)deltaTime; return true; }
	virtual void Settle(CutsceneStage& stage) { (void)stage; }
};
