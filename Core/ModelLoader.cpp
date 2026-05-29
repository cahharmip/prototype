#pragma once
#include "ModelLoader.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#pragma comment(lib, "assimp-vc143-mtd.lib")

bool ModelLoader::Load(const std::string& filepath, std::vector<VERTEX>& outVertices, std::vector<UINT>& outIndices, bool flipWinding)
{
	Assimp::Importer importer;

	UINT flags = aiProcess_Triangulate | //make all faces are triiangles
		aiProcess_FlipUVs |  // flip V- OBJ/FBX V=0 is bottom, DX V=0 is top
		aiProcess_CalcTangentSpace | //useful for normal maps
		aiProcess_GenNormals;// auto-generate normals if mesh has none

	if (flipWinding) { flags |= aiProcess_FlipWindingOrder; }

	const aiScene* scene = importer.ReadFile(filepath,flags);

	if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
	{
		MessageBox(nullptr, L"Assimp failed to load model", L"Error", MB_OK);
		return false;
	}

	outVertices.clear();
	outIndices.clear();

	// loop all meshes in the scene
	for (UINT m = 0; m < scene->mNumMeshes; ++m)
	{
		aiMesh* mesh = scene->mMeshes[m];

		//vertices
		for (UINT i = 0; i < mesh->mNumVertices; ++i)
		{
			VERTEX v = {};

			v.position = {
				mesh->mVertices[i].x,
				mesh->mVertices[i].y,
				mesh->mVertices[i].z
			};

			if (mesh->HasNormals())
			{
				v.normal = {
					mesh->mNormals[i].x,
					mesh->mNormals[i].y,
					mesh->mNormals[i].z
				};
			}

			if (mesh->mTextureCoords[0])
			{
				v.uv = {
					mesh->mTextureCoords[0][i].x,
					mesh->mTextureCoords[0][i].y
				};
			}
			v.color = { 1.0f, 1.0f, 1.0f, 1.0f };
			outVertices.push_back(v);
		}

		//indices
		UINT indexOffset = (UINT)outVertices.size() - mesh->mNumVertices;
		for (UINT i = 0; i < mesh->mNumFaces; ++i)
		{
			aiFace& face = mesh->mFaces[i];
			for (UINT j = 0; j < face.mNumIndices; ++j)
			{
				outIndices.push_back(indexOffset + face.mIndices[j]);
			}
		}
	}

	return true;
}