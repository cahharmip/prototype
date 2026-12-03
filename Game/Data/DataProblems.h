#pragma once
#include <string>
#include <vector>

// what reading one file found. An error means the file could not be used at all (missing, not JSON, no way to
// convert its version); a warning means a value was ignored or corrected and the rest of the file was read.
struct DataProblems
{
	std::vector<std::string> errors;
	std::vector<std::string> warnings;

	void Error(const std::string& text) { errors.push_back(text); }
	void Warn(const std::string& text) { warnings.push_back(text); }
	bool HasErrors() const { return !errors.empty(); }
	bool IsEmpty() const { return errors.empty() && warnings.empty(); }
	// one block in the log per file, nothing when the file was clean
	void Log(const std::string& sourceName) const;
};
