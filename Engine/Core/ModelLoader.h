#pragma once
#include "../../pch.h"
#include "../../Types.h"

class ModelLoader
{
public:
	static bool Load(const std::string& filepath,std::vector<VERTEX>& outVertices,std::vector<UINT>& outIndices, bool flipWinding = false, std::vector<unsigned char>* outTextData = nullptr);
};