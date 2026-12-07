#pragma once
#include "../pch.h"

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
	static constexpr int kFrames = 4;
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

	const char* m_labels[kMarks] = {};
	float m_ms[kMarks] = {};
	int m_count = 0;
	float m_totalMs = 0.0f;
};
