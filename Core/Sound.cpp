#include "Sound.h"
#include <cstdio>
#include <exception>

#pragma comment(lib, "DirectXTK.lib") // ThirdParty/DirectXTK/lib/x64/<Configuration>/ (Library Directories)
#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "ole32.lib")     // CoInitializeEx / CoUninitialize

std::unique_ptr<DirectX::AudioEngine> Sound::m_engine;
std::unordered_map<std::wstring, std::unique_ptr<DirectX::SoundEffect>> Sound::m_effects;
std::unique_ptr<DirectX::SoundEffectInstance> Sound::m_bgm;
bool Sound::m_comInitialized = false;

namespace
{
	constexpr const wchar_t* kSeDir = L"Game/Assets/Sound/";
	constexpr const wchar_t* kBgmDir = L"Game/Assets/Bgm/";

	std::wstring ResolvePath(const wchar_t* defaultDir, const std::wstring& fileName)
	{
		if (fileName.find(L'\\') != std::wstring::npos || fileName.find(L'/') != std::wstring::npos)
		{
			return fileName;
		}
		return defaultDir + fileName;
	}
}

HRESULT Sound::Init()
{
	if (m_engine) return S_OK; // already initialized

	HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (SUCCEEDED(hr))
	{
		m_comInitialized = true; // only the one who initialized COM uninitializes it (in Dispose)
	}
	else if (hr != RPC_E_CHANGED_MODE) // someone else already initialized COM in another mode: fine, use it
	{
		return hr;
	}

	DirectX::AUDIO_ENGINE_FLAGS flags = DirectX::AudioEngine_Default;
#ifdef _DEBUG
	flags |= DirectX::AudioEngine_Debug; // XAudio2 debug output
#endif

	try
	{
		m_engine = std::make_unique<DirectX::AudioEngine>(flags);
	}
	catch (const std::exception& e)
	{
		Debug::Log(L"Sound: init failed: " + Debug::ToWideString(e.what()) + L"\n");
		m_engine.reset();
		return E_FAIL;
	}
	return S_OK;
}

void Sound::Update()
{
	if (!m_engine) return;

	if (!m_engine->Update() && m_engine->IsCriticalError())
	{
		m_engine->Reset(); // the audio device was lost (headphones unplugged...): try again
	}
}

void Sound::Dispose()
{
	StopBgm();

	m_engine.reset();
	m_effects.clear();

	if (m_comInitialized)
	{
		CoUninitialize();
		m_comInitialized = false;
	}
}

void Sound::PlaySe(const std::wstring& fileName, float volume, float pitch)
{
	if (!m_engine) return;

	if (DirectX::SoundEffect* effect = GetOrLoad(ResolvePath(kSeDir, fileName)))
	{
		effect->Play(volume, pitch, 0.0f); // (volume, pitch, pan)
	}
}

void Sound::PlayBgm(const std::wstring& fileName, float volume, bool loop)
{
	if (!m_engine) return;

	DirectX::SoundEffect* effect = GetOrLoad(ResolvePath(kBgmDir, fileName));
	if (effect == nullptr) return;

	StopBgm();

	m_bgm = effect->CreateInstance();
	if (!m_bgm) return;

	m_bgm->SetVolume(volume);
	m_bgm->Play(loop);
}

void Sound::StopBgm()
{
	if (m_bgm)
	{
		m_bgm->Stop();
		m_bgm.reset();
	}
}

void Sound::SetBgmVolume(float volume)
{
	if (m_bgm) m_bgm->SetVolume(volume);
}

DirectX::SoundEffect* Sound::GetOrLoad(const std::wstring& path)
{
	if (!m_engine) return nullptr;

	auto it = m_effects.find(path);
	if (it != m_effects.end()) return it->second.get();

	try
	{
		auto effect = std::make_unique<DirectX::SoundEffect>(m_engine.get(), path.c_str());
		DirectX::SoundEffect* raw = effect.get();
		m_effects.emplace(path, std::move(effect));
		return raw;
	}
	catch (const std::exception&)
	{
		Debug::Log(L"Sound: failed to load " + path + L"\n");
		m_effects.emplace(path, nullptr);
		return nullptr;
	}
}
