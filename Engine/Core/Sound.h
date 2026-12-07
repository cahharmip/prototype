#pragma once
#include "../pch.h"
#include <Audio.h>

class Sound
{
public:
	static HRESULT Init();
	static void Update();
	static void Dispose();

	static void PlaySe(const std::wstring& fileName, float volume = 1.0f, float pitch = 0.0f);
	static void PlayBgm(const std::wstring& fileName, float volume = 1.0f, bool loop = true);
	static void StopBgm();
	static void SetBgmVolume(float volume);

	static bool IsInitialized() { return m_engine != nullptr; }

private:
	static DirectX::SoundEffect* GetOrLoad(const std::wstring& path);

	static std::unique_ptr<DirectX::AudioEngine> m_engine;
	static std::unordered_map<std::wstring, std::unique_ptr<DirectX::SoundEffect>> m_effects;
	static std::unique_ptr<DirectX::SoundEffectInstance> m_bgm;
	static bool m_comInitialized;
};
