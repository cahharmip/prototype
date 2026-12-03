#include "DataProblems.h"
#include "../../Engine/pch.h"

void DataProblems::Log(const std::string& sourceName) const
{
	if (IsEmpty()) return;
	const std::wstring source = Debug::ToWideString(sourceName.c_str());
	std::wstring message;
	if (HasErrors())
	{
		message += L"DATA REFUSED " + source + L" (" + std::to_wstring(errors.size()) + L" errors, nothing in it is used):\n";
		for (const std::string& error : errors) message += L"  - " + Debug::ToWideString(error.c_str()) + L"\n";
	}
	if (!warnings.empty())
	{
		message += L"DATA " + source + L": " + std::to_wstring(warnings.size()) + L" warnings (the rest was read):\n";
		for (const std::string& warning : warnings) message += L"  - " + Debug::ToWideString(warning.c_str()) + L"\n";
	}
	Debug::Log(message);
}
