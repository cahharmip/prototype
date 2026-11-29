#pragma once
#include <functional>

class ITimelineTrack //Should force to setup onStart and onEnd first.
{
public:
	virtual ~ITimelineTrack() = default;

	using onStartFunc = std::function<void()>;
	using onEndFunc = std::function<void()>;
	
	virtual void Update(int frame) 
	{
		if (!isStarted && frame >= startFrame)
		{
			if (onStart != nullptr) onStart();
			isStarted = true;
		}

		if (isStarted && frame >= endFrame && !isFinised)
		{
			if (onEnd != nullptr) onEnd();
			isFinised = true;
		}
	};

	//Timelines calls this every tick with the exact frame. In slow motion lerp between them instead.
	virtual void UpdateAt(float frame) { Update((int)frame); }
	// Timelines call this on every track BEFORE any UpdateAt of the same tick: a track that writes a value when it
	// leaves its window does it here, so it can never overwrite a window that starts on the same frame.
	virtual void LeaveAt(float frame) {}

	virtual void Reset() {};

	onStartFunc onStart = nullptr;
	onEndFunc onEnd = nullptr;
	int startFrame = 0;
	int endFrame = 0;
	bool isStarted = false;
	bool isFinised = false;
protected:
	int m_current_frame = 0;
};