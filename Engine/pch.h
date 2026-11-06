#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d3dcommon.h>
#include <DirectXMath.h>
#include <dxgiformat.h>
#include <vector>
#include <string>
#include <memory>
#include <map>
#include <unordered_map>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

class Debug
{
public:
	static void Log(const std::wstring& msg) { 
        OutputDebugStringW(msg.c_str()); 
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        if (h != nullptr && h != INVALID_HANDLE_VALUE)
        {
            DWORD written = 0;
            WriteConsoleW(h, msg.c_str(), (DWORD)msg.size(), &written, nullptr);
        }
    };
    static std::wstring ToWideString(const char* s)
    {
        if (!s || !*s) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
        std::wstring result(len - 1, 0);   // -1: drop the null terminator MultiByteToWideChar counts
        MultiByteToWideChar(CP_UTF8, 0, s, -1, result.data(), len);
        return result;
    }
};