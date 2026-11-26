#pragma once
#include "../pch.h"

// Render debug: how long each pass takes ON THE GPU (the CPU only queues commands, so a CPU timer can't see it).
// Timestamp queries between passes (D3D11_QUERY_TIMESTAMP + TIMESTAMP_DISJOINT for the clock rate); the GPU runs
// a few frames behind, so results are read kFrames frames later, without waiting (no stall).
//   BeginFrame() ... Mark("Shadow map") ... Mark("Scene") ... Mark("Post") ... EndFrame()
// Each Mark's time = since the previous mark. Labels must be string literals (stored as pointers).
class GpuProfiler
{
public:
	static GpuProfiler& Get()
	{
		static GpuProfiler instance;
		return instance;
	}

	bool Init(ID3D11Device* device);
	void BeginFrame(ID3D11DeviceContext* context);
	void Mark(ID3D11DeviceContext* context, const char* label);
	void EndFrame(ID3D11DeviceContext* context);
	void DrawUI();

private:
	GpuProfiler() = default;
	static constexpr int kFrames = 4;   // queries in flight: frame N is read at N + 4
	static constexpr int kMarks = 12;

	struct Frame
	{
		Microsoft::WRL::ComPtr<ID3D11Query> disjoint;
		Microsoft::WRL::ComPtr<ID3D11Query> stamps[kMarks];
		const char* labels[kMarks] = {};
		int count = 0;
		bool issued = false;
	};
	Frame m_frames[kFrames];
	int m_current = 0;
	bool m_ready = false;
	bool m_inFrame = false;

	// last read results, smoothed so the numbers are readable (exponential average, ~0.5 s)
	const char* m_labels[kMarks] = {};
	float m_ms[kMarks] = {};
	int m_count = 0;
	float m_totalMs = 0.0f;
};
