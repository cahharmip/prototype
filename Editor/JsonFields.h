#pragma once
#include "ActorDocument.h"
#include <functional>
#include <string>
#include <vector>

namespace JsonFields
{
	using Path = std::vector<std::string>;
	using Edit = std::function<void(const Path& path, const OrderedJson& value)>;

	void Draw(const char* id, const OrderedJson& object, const Edit& edit, const std::vector<std::string>& skip = {});
	void SetAt(OrderedJson& root, const Path& path, const OrderedJson& value);
}
