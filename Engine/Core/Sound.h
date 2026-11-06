#pragma once
#include "../../pch.h"
#include <Audio.h> // DirectXTK for Audio (XAudio2): DirectX::AudioEngine / SoundEffect / SoundEffectInstance

// Sound for the whole game. A static class, ported from the GP11 shooting game's AudioEngine.
// Renamed to "Sound" (file + class) so it never clashes with DirectX::AudioEngine in a file that has `using namespace DirectX`.
//
// Several sounds play at the same time (XAudio2 mixes them), unlike the slice 5c PlaySound placeholder.
// A file name alone is looked up in the default folder (SE: Game/Assets/Sound/, BGM: Game/Assets/Bgm/);
// a name with a slash is used as a path.
//
// Wiring (main.cpp):
//   before game->Init : Sound::Init();
//   every frame       : Sound::Update();   // cleans up finished one-shots, detects a lost device
//   after Dispose     : Sound::Dispose();
//   anywhere          : Sound::PlaySe(L"hit.wav");
//
// If Init fails (no audio device), every Play does nothing: the game still runs.
class Sound
{
public:
	static HRESULT Init();
	static void Update();
	static void Dispose(); // order: BGM -> SE cache -> engine -> COM. Do not change it.

	static void PlaySe(const std::wstring& fileName, float volume = 1.0f, float pitch = 0.0f); // one-shot, can overlap itself. pitch: -1 (octave down) .. +1 (octave up)
	static void PlayBgm(const std::wstring& fileName, float volume = 1.0f, bool loop = true); // replaces the playing BGM
	static void StopBgm();
	static void SetBgmVolume(float volume); // 0..1

	static bool IsInitialized() { return m_engine != nullptr; }

private:
	static DirectX::SoundEffect* GetOrLoad(const std::wstring& path); // loads the WAV once; nullptr on failure

	static std::unique_ptr<DirectX::AudioEngine> m_engine;
	static std::unordered_map<std::wstring, std::unique_ptr<DirectX::SoundEffect>> m_effects; // a failed load is stored as nullptr, so we don't hit the disk every time
	static std::unique_ptr<DirectX::SoundEffectInstance> m_bgm; // must die before the SoundEffect it came from
	static bool m_comInitialized;
};
