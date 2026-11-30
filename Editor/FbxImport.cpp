#include "FbxImport.h"
#include <windows.h>
#include <commdlg.h>
#include <filesystem>
#include <vector>
#pragma comment(lib, "comdlg32.lib")

namespace
{
	std::wstring Wide(const std::string& s)
	{
		if (s.empty()) return {};
		const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
		return w;
	}
	std::string Narrow(const std::wstring& w)
	{
		if (w.empty()) return {};
		const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
		std::string s(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
		return s;
	}
	// AssetConverter.exe sits next to the editor's own exe (both are built into x64\<Configuration>\)
	std::wstring ConverterPath()
	{
		wchar_t self[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, self, MAX_PATH);
		return (std::filesystem::path(self).parent_path() / L"AssetConverter.exe").wstring();
	}
}

bool FbxImport::PickFbx(std::string& path)
{
	wchar_t file[MAX_PATH] = {};
	OPENFILENAMEW ofn{};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFilter = L"FBX animation (*.fbx)\0*.fbx\0";
	ofn.lpstrFile = file;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrTitle = L"Import an animation";
	// NOCHANGEDIR: the editor's working folder is the repo root; every asset path is relative to it
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	if (!GetOpenFileNameW(&ofn)) return false;
	path = Narrow(file);
	return true;
}

bool FbxImport::ConvertAnimation(const std::string& fbx, const std::string& anim, bool inPlace, std::string& message)
{
	const std::wstring exe = ConverterPath();
	if (!std::filesystem::exists(exe)) { message = "AssetConverter.exe is missing next to the editor: build Tools/AssetConverter"; return false; }

	// its stderr goes into a pipe the editor reads after it exits (the one line that says why)
	SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
	HANDLE readEnd = nullptr, writeEnd = nullptr;
	if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) { message = "could not start the converter (pipe)"; return false; }
	SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
	STARTUPINFOW si{};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = writeEnd;
	si.hStdError = writeEnd;
	PROCESS_INFORMATION pi{};
	std::wstring command = L"\"" + exe + L"\" --anim \"" + Wide(fbx) + L"\" \"" + Wide(anim) + L"\"" + (inPlace ? L" --in-place" : L"");
	std::vector<wchar_t> line(command.begin(), command.end());
	line.push_back(L'\0');
	const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
	CloseHandle(writeEnd);
	if (!started) { CloseHandle(readEnd); message = "could not start AssetConverter.exe"; return false; }

	std::string output;
	char buffer[512];
	DWORD got = 0;
	while (ReadFile(readEnd, buffer, sizeof(buffer), &got, nullptr) && got > 0) output.append(buffer, got);
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	CloseHandle(readEnd);
	while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) output.pop_back();
	message = output;
	return code == 0;
}

std::string FbxImport::ClipIdFor(const std::string& fbx)
{
	const std::string stem = Narrow(std::filesystem::path(Wide(fbx)).stem().wstring());
	std::string id;
	for (char c : stem)
		id += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '_';
	return id.empty() ? std::string("imported") : id;
}

std::string FbxImport::AnimPathFor(const std::string& actorId, const std::string& fbx)
{
	return "Game/Assets/Animations/Imported/" + actorId + "/" + ClipIdFor(fbx) + ".anim";
}
