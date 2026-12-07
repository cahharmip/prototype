#pragma once
#include <string>
#include <vector>

struct DataProblems
{
	std::vector<std::string> errors;
	std::vector<std::string> warnings;

	void Error(const std::string& text) { errors.push_back(text); }
	void Warn(const std::string& text) { warnings.push_back(text); }
	bool HasErrors() const { return !errors.empty(); }
	bool IsEmpty() const { return errors.empty() && warnings.empty(); }
	void Log(const std::string& sourceName) const;
};
