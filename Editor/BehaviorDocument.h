#pragma once
#include "ActorDocument.h"
#include <string>
#include <vector>

namespace BehaviorFormat
{
	struct Pick
	{
		std::string id;
		std::string name;
	};

	struct Vocabulary
	{
		bool readInput = false;
		std::vector<Pick> inputs;
		std::vector<Pick> stats;
		std::vector<Pick> effects;
		std::vector<Pick> signals;
		size_t ownSignals = 0;
		std::vector<Pick> params;
		std::vector<Pick> modes;
		std::vector<std::vector<Pick>> modeOptions;
		const std::vector<Pick>& OptionsOf(const std::string& modeId) const;
		std::vector<std::string> tasks;
		std::string NameOf(const std::vector<Pick>& list, const std::string& id) const;
	};
	Vocabulary Collect(const OrderedJson& doc, int layer, const ActorLoadContext& context);

	const std::vector<std::string>& GetStateOrder();
	const std::vector<std::string>& GetLayerOrder();

	const OrderedJson* Layers(const OrderedJson& doc);
	const OrderedJson* States(const OrderedJson& doc, int layer);
	std::string Text(const OrderedJson& j, const char* key);
	int IndexOf(const OrderedJson& states, const std::string& id);
	int ParentOf(const OrderedJson& states, int state);
	int Depth(const OrderedJson& states, int state);
	int SubtreeEnd(const OrderedJson& states, int state);

	int AddLayer(OrderedJson& doc, const std::string& name);
	int AddState(OrderedJson& doc, int layer, const std::string& name, bool group, int parent, int after);
	int MoveState(OrderedJson& doc, int layer, int state, int direction);
	int SetParent(OrderedJson& doc, int layer, int state, int parent);
	bool IsUnder(const OrderedJson& states, int state, int ancestor);
	bool CanRemove(const OrderedJson& states, int state);
	int RemoveState(OrderedJson& doc, int layer, int state);

	void SetStateKey(OrderedJson& state, const std::string& key, const OrderedJson& value);
	void AddRow(OrderedJson& owner, const char* list, OrderedJson row);

	std::string RowText(const OrderedJson& row, const Vocabulary& v);
	std::string ActionText(const OrderedJson& action, const Vocabulary& v, const OrderedJson& state);
	enum class RowKind { Input, Stat, Effect, Current, Signal, TaskDone, Mode, Unknown };
	RowKind KindOf(const OrderedJson& row);

	std::vector<std::string> Warnings(const OrderedJson& doc);

	bool ProblemPlace(const std::string& problem, int& layer, int& state);
	std::string Readable(const std::string& problem, const OrderedJson& doc);
	bool Known(const OrderedJson& row, const Vocabulary& v);
}
