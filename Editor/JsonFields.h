#pragma once
#include "ActorDocument.h"
#include <functional>
#include <string>
#include <vector>

// The plain values of a settings object as editor fields: numbers, true / false, text, lists of 2 to 4 numbers, and
// nested objects as their own group. A list of objects (a combo, blend-space samples) is shown, not edited here.
// A field commits when it is let go (one undo step per edit, not per typed digit): `edit` gets the key path from the
// drawn object and the new value.
namespace JsonFields
{
	using Path = std::vector<std::string>;
	using Edit = std::function<void(const Path& path, const OrderedJson& value)>;

	// `skip`: keys drawn elsewhere (a state's timeline names are picked in their own field)
	void Draw(const char* id, const OrderedJson& object, const Edit& edit, const std::vector<std::string>& skip = {});
	// the value at `path` in `root` set, its objects kept in their key order
	void SetAt(OrderedJson& root, const Path& path, const OrderedJson& value);
}
