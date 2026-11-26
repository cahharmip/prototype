#include "GpuProfiler.h"
#include "../Library/imgui/imgui.h"

bool GpuProfiler::Init(ID3D11Device* device)
{
	D3D11_QUERY_DESC dj{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
	D3D11_QUERY_DESC ts{ D3D11_QUERY_TIMESTAMP, 0 };
	for (Frame& f : m_frames)
	{
		if (FAILED(device->CreateQuery(&dj, &f.disjoint))) return false;
		for (auto& q : f.stamps)
			if (FAILED(device->CreateQuery(&ts, &q))) return false;
	}
	m_ready = true;
	return true;
}

void GpuProfiler::BeginFrame(ID3D11DeviceContext* context)
{
	if (!m_ready) return;
	Frame& f = m_frames[m_current];
	context->Begin(f.disjoint.Get());
	context->End(f.stamps[0].Get());
	f.labels[0] = "start";
	f.count = 1;
	m_inFrame = true;
}

void GpuProfiler::Mark(ID3D11DeviceContext* context, const char* label)
{
	if (!m_inFrame) return;
	Frame& f = m_frames[m_current];
	if (f.count >= kMarks) return;
	context->End(f.stamps[f.count].Get());
	f.labels[f.count++] = label;
}

void GpuProfiler::EndFrame(ID3D11DeviceContext* context)
{
	if (!m_inFrame) return;
	m_inFrame = false;
	Frame& f = m_frames[m_current];
	context->End(f.disjoint.Get());
	f.issued = true;
	m_current = (m_current + 1) % kFrames;

	// the oldest frame in the ring: its results are (almost always) ready by now; if not, just skip this read
	Frame& old = m_frames[m_current];
	if (!old.issued) return;
	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
	if (context->GetData(old.disjoint.Get(), &dj, sizeof(dj), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK || dj.Disjoint) return;
	UINT64 stamps[kMarks] = {};
	for (int i = 0; i < old.count; ++i)
		if (context->GetData(old.stamps[i].Get(), &stamps[i], sizeof(UINT64), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;

	const float toMs = 1000.0f / (float)dj.Frequency;
	const bool sameLayout = old.count - 1 == m_count;
	m_count = old.count - 1;
	m_totalMs = 0.0f;
	for (int i = 1; i < old.count; ++i)
	{
		float ms = (float)(stamps[i] - stamps[i - 1]) * toMs;
		m_labels[i - 1] = old.labels[i];
		m_ms[i - 1] = sameLayout ? m_ms[i - 1] + (ms - m_ms[i - 1]) * 0.05f : ms;
		m_totalMs += m_ms[i - 1];
	}
}

void GpuProfiler::DrawUI()
{
	if (!m_ready) { ImGui::TextDisabled("GPU timer queries unavailable"); return; }
	if (ImGui::BeginTable("gpu", 2, ImGuiTableFlags_SizingFixedFit))
	{
		for (int i = 0; i < m_count; ++i)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn(); ImGui::TextUnformatted(m_labels[i]);
			ImGui::TableNextColumn(); ImGui::Text("%6.2f ms", m_ms[i]);
		}
		ImGui::TableNextRow();
		ImGui::TableNextColumn(); ImGui::TextUnformatted("GPU total");
		ImGui::TableNextColumn(); ImGui::Text("%6.2f ms", m_totalMs);
		ImGui::EndTable();
	}
	ImGui::TextDisabled("budget at 60 fps: 16.67 ms (vsync wait not counted)");
}
