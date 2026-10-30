#include "ResourceManager.h"
#include "AssetCache.h"

ResourceManager* ResourceManager::m_instance = nullptr;

namespace Helper
{
	void DumpBoneTree(BoneNode* node, int depth = 0)
	{
		std::string indent(depth * 2, ' ');
		Debug::Log(Debug::ToWideString(indent.c_str()) + Debug::ToWideString(node->nodeName.c_str()) + L" (parent: " + (node->m_parent ? Debug::ToWideString(node->m_parent->nodeName.c_str()) : L"none") + L")\n");

		for (auto& child : node->m_children)
			DumpBoneTree(child.get(), depth + 1);
	}
};

void ResourceManager::Init(ID3D11Device* device)
{
	if (m_instance == nullptr)	m_instance = new ResourceManager(device);
}

ResourceManager& ResourceManager::GetInstance()
{
	return *m_instance;
}

MeshData* ResourceManager::LoadModel(std::string filepath, std::string textureDirectory, bool doCache)
{
	auto mesh = m_model_data_dictionary.find(filepath);
	if ( mesh != m_model_data_dictionary.end())
	{
		return &mesh->second;
	}

	// A converted static model (asset_pipeline_playground: convert_arena.bat): no Assimp, the file is read straight
	// into MeshData; only the textures are made here. (Always kept in the dictionary.)
	const std::string modelExt = ".model";
	if (filepath.size() > modelExt.size() && filepath.compare(filepath.size() - modelExt.size(), modelExt.size(), modelExt) == 0)
	{
		MeshData converted{};
		std::vector<std::vector<unsigned char>> textureBytes;
		if (!AssetCache::ReadModelFile(filepath, converted, textureBytes))
		{
			std::wstring wstr(filepath.begin(), filepath.end());
			MessageBox(nullptr, wstr.c_str(), L"ResourceManager: .model file missing or broken", MB_OK);
			return nullptr;
		}

		converted.texture.resize(textureBytes.size()); // one slot per material, empty = nullptr (Draw binds nothing)
		for (size_t m = 0; m < textureBytes.size(); ++m)
		{
			if (textureBytes[m].empty()) continue;
			std::unique_ptr<Texture> texture = std::make_unique<Texture>();
			if (texture->LoadFromMemory(m_device, textureBytes[m].data(), (int)textureBytes[m].size())) converted.texture[m] = std::move(texture);
		}

		m_model_data_dictionary[filepath] = std::move(converted);
		return &m_model_data_dictionary[filepath];
	}

	Assimp::Importer importer;
	std::vector<std::vector<AssimpVERTEX>> aiVertices;
	std::vector<std::vector<unsigned int>> aiIndices{};
	std::vector<AssimpMaterial> aiMaterials{};
	std::unordered_map<std::string, AssimpBONE> aiBoneDictionary{};
	std::vector<std::vector<AssimpBONE>> aiBonesPerMeshes{};

	UINT flags = aiProcess_Triangulate | //make all faces are triiangles
		aiProcess_FlipUVs |  // flip V- OBJ/FBX V=0 is bottom, DX V=0 is top
		aiProcess_CalcTangentSpace | //useful for normal maps
		aiProcess_GenNormals|// auto-generate normals if mesh has none
		aiProcess_PopulateArmatureData|
		aiProcess_FlipWindingOrder|
		aiProcess_LimitBoneWeights;

	const aiScene* scene = importer.ReadFile(filepath, flags);

	if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
	{
		MessageBox(nullptr, L"Assimp failed to load model", L"Error", MB_OK);
		return {};
	}


	MeshData meshData{};

	aiVertices.clear();	
	aiIndices.clear();	
	aiMaterials.clear();
	aiBoneDictionary.clear();
	aiBonesPerMeshes.clear();

	GetMaterialData(scene, textureDirectory, meshData.texture, aiMaterials);

	aiVertices.resize(scene->mNumMeshes);

	for (unsigned int m = 0; m < scene->mNumMeshes; m++)
	{
		aiMesh* mesh = scene->mMeshes[m];

		std::string meshname = std::string(mesh->mName.C_Str());

		for (unsigned int vidx = 0; vidx < mesh->mNumVertices; vidx++)
		{
			AssimpVERTEX	v{};
			v.meshname = meshname;		// メッシュ名セット

			v.pos = mesh->mVertices[vidx];

			v.materialindex = mesh->mMaterialIndex;

			v.mtrlname = aiMaterials[mesh->mMaterialIndex].mtrlname;

			if (mesh->HasNormals()) {
				v.normal = mesh->mNormals[vidx];
			}
			else
			{
				v.normal = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			if (mesh->HasVertexColors(0)) {
				v.color = mesh->mColors[0][vidx];
			}
			else
			{
				v.color = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
			}

			if (mesh->HasTextureCoords(0)) {
				v.uv = mesh->mTextureCoords[0][vidx];
			}
			else
			{
				v.uv = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			aiVertices[m].push_back(v);
		}
	}

	aiIndices.resize(scene->mNumMeshes);
	for (unsigned int m = 0; m < scene->mNumMeshes; m++)
	{
		aiMesh* mesh = scene->mMeshes[m];

		std::string meshname = std::string(mesh->mName.C_Str());

		for (unsigned int fidx = 0; fidx < mesh->mNumFaces; fidx++)
		{
			aiFace face = mesh->mFaces[fidx];

			//	assert(face.mNumIndices == 3);	// 三角形のみ対応   car000.x　対応
			assert(face.mNumIndices <= 3);	// 三角形以下であればOK（縮退ポリゴン）

			for (unsigned int i = 0; i < face.mNumIndices; i++)
			{
				aiIndices[m].push_back(face.mIndices[i]);
			}
		}
	}

	meshData.subMeshs.resize(scene->mNumMeshes);
	for (unsigned int m = 0; m < meshData.subMeshs.size(); m++)
	{
		meshData.subMeshs[m].indexNum  = static_cast<unsigned int>(aiIndices[m].size());
		meshData.subMeshs[m].vertexNum = static_cast<unsigned int>(aiVertices[m].size());
		meshData.subMeshs[m].vertexBase = 0;
		meshData.subMeshs[m].indexBase  = 0;
		meshData.subMeshs[m].meshname   = aiVertices[m][0].meshname;
		meshData.subMeshs[m].mtrlname   = aiVertices[m][0].mtrlname;
		meshData.subMeshs[m].materialindex = aiVertices[m][0].materialindex;
	}

	for (int m = 0; m < meshData.subMeshs.size(); m++)
	{
		meshData.subMeshs[m].vertexBase = 0;
		for (int i = m - 1; i >= 0; i--) {
			meshData.subMeshs[m].vertexBase += meshData.subMeshs[i].vertexNum;
		}

		meshData.subMeshs[m].indexBase = 0;
		for (int i = m - 1; i >= 0; i--) {
			meshData.subMeshs[m].indexBase += meshData.subMeshs[i].indexNum;
		}
	}

	GetBone(scene, aiBoneDictionary, aiBonesPerMeshes, aiVertices, meshData.boneTree);

	CreateMeshData(meshData, aiVertices, aiIndices, aiMaterials, aiBoneDictionary, aiBonesPerMeshes);

	//Helper::DumpBoneTree(&g_BoneNodeTree);
	if (doCache)
	{
		m_model_data_dictionary[filepath] = std::move(meshData);
		return &m_model_data_dictionary[filepath];
	}
	else
	{
		m_temp_model_data = std::move(meshData);
		return &m_temp_model_data;
	}
}

bool ResourceManager::LoadAnimation(std::string filepath, std::string setName, std::string bindMeshFilepath)
{
	if (m_animation_data_dictionary.find(setName) != m_animation_data_dictionary.end())
	{
		return true;
	}

	const MeshData* bindMesh = nullptr;
	auto bindIt = m_model_data_dictionary.find(bindMeshFilepath);
	if (bindIt != m_model_data_dictionary.end()) bindMesh = &bindIt->second;

	// An authored clip from the animation editor (Game/Assets/Model/Animations/Edited/*.anim): no FBX at all
	const std::string animExt = ".anim";
	if (filepath.size() > animExt.size() && filepath.compare(filepath.size() - animExt.size(), animExt.size(), animExt) == 0)
	{
		AnimationData authored;
		if (!AssetCache::ReadAnimationFile(filepath, authored, bindMesh))
		{
			std::wstring wstr(filepath.begin(), filepath.end());
			MessageBox(nullptr, wstr.c_str(), L"ResourceManager: .anim file missing or broken", MB_OK);
			return false;
		}
		authored.animationName = setName;
		m_animation_data_dictionary[setName] = std::move(authored);
		return true;
	}

	UINT flags = aiProcess_Triangulate | //make all faces are triiangles
		aiProcess_FlipUVs |  // flip V- OBJ/FBX V=0 is bottom, DX V=0 is top
		aiProcess_CalcTangentSpace | //useful for normal maps
		aiProcess_GenNormals |// auto-generate normals if mesh has none
		aiProcess_PopulateArmatureData |
		aiProcess_FlipWindingOrder |
		aiProcess_LimitBoneWeights;

	const aiScene* scene = m_animationImporter.ReadFile(filepath, flags);
	if (scene == nullptr)
	{
		std::wstring wstr(filepath.begin(), filepath.end());
		MessageBox(nullptr, wstr.c_str(), L"ResourceManager: Animation not found", MB_OK);
		return false;
	}

	AnimationData animData;
	auto it = m_model_data_dictionary.find(bindMeshFilepath);
	if (it != m_model_data_dictionary.end())
	{
		animData.CreateAnimationDataFromAssimpAnimation(scene, &m_model_data_dictionary[bindMeshFilepath]);
	}
	else
	{
		animData.CreateAnimationDataFromAssimpAnimation(scene, nullptr);
	}
	animData.animationName = setName;
	m_animation_data_dictionary[setName] = animData;

	return true;
}

AnimationData& ResourceManager::GetAnimationData(const char* name)
{
	auto it = m_animation_data_dictionary.find(name);
	assert(it != m_animation_data_dictionary.end());
	return it->second;
}

void ResourceManager::CreateMeshData(MeshData& meshData, std::vector<std::vector<AssimpVERTEX>> aiVertices, std::vector<std::vector<unsigned int>> aiIndices, std::vector<AssimpMaterial> aiMaterials, std::unordered_map<std::string, AssimpBONE> aiBoneDictionary, std::vector<std::vector<AssimpBONE>> aiBonesPerMeshes)
{
	for (const auto& mv : aiVertices)
	{
		for (auto& v : mv)
		{
			VERTEX vertex{};
			vertex.position = { v.pos.x, v.pos.y, v.pos.z };
			vertex.normal = { v.normal.x, v.normal.y, v.normal.z };
			vertex.uv = { v.uv.x, v.uv.y };
			vertex.color = { v.color.r, v.color.g, v.color.b, v.color.a };

			for (int i = 0; i < 4; i++)
			{
				vertex.boneIndex[i] = 0;
				vertex.boneWeight[i] = 0.0f;
			}

			for (int i = 0; i < v.boneCount; i++)
			{
				vertex.boneIndex[i] = v.boneIndex[i];
				vertex.boneWeight[i] = v.boneWeight[i];
			}

			meshData.vertices.emplace_back(vertex);
		}
	}

	// インデックスデータ作成
	UINT base = 0;
	for (size_t m = 0; m < aiIndices.size(); m++)
	{
		for (auto& index : aiIndices[m])
		{
			meshData.indices.emplace_back(index + base);
		}
		base += (UINT)aiVertices[m].size();
	}

	for (const auto& m : aiMaterials) //TODO: Data didn't use yet.
	{
		Material material{};
		material.ambient  = { m.ambient.r,  m.ambient.g,  m.ambient.b,   m.ambient.a };
		material.diffuse  = { m.diffuse.r,  m.diffuse.g,  m.diffuse.b,   m.diffuse.a };
		material.specular = { m.specular.r, m.specular.g, m.specular.b, m.specular.a };
		material.emission = { m.emission.r, m.emission.g, m.emission.b, m.emission.a };
		material.shininess = m.shininess;
		if (m.diffusetexturename.empty())
		{
			material.textureEnable = false;
			meshData.diffusetexturenames.emplace_back("");
		}
		else
		{
			material.textureEnable = true;
			meshData.diffusetexturenames.emplace_back(m.diffusetexturename);
		}

		meshData.materials.emplace_back(material);
	}

	for (auto& asimpbone : aiBoneDictionary) {
		Bone dxbone;

		dxbone.meshname = asimpbone.second.meshname;
		dxbone.armaturename = asimpbone.second.armaturename;
		dxbone.bonename = asimpbone.second.bonename;
		dxbone.idx = asimpbone.second.idx;

		dxbone.offsetMatrix = ResourceManager::aiToXMFloat4x4(asimpbone.second.offsetMatrix);
		dxbone.animationMatrix = ResourceManager::aiToXMFloat4x4(asimpbone.second.animationMatrix);
		dxbone.matrix = ResourceManager::aiToXMFloat4x4(asimpbone.second.matrix);

		dxbone.weights.clear();
		for (auto& asimpweight : asimpbone.second.weights)
		{
			WEIGHT dxweight;
			dxweight.bonename = asimpweight.bonename;
			dxweight.meshname = asimpweight.meshname;
			dxweight.vertexindex = asimpweight.vertexindex;
			dxweight.weight = asimpweight.weight;
			dxbone.weights.push_back(dxweight);
		}

		meshData.boneDictionary[asimpbone.first] = dxbone;
	}

}

bool ResourceManager:: GetMaterialData(const aiScene* scene, std::string texturedirectory, std::vector<std::unique_ptr<Texture>>& diffuseTextures, std::vector<AssimpMaterial>& aiMaterials)
{
	diffuseTextures.resize(scene->mNumMaterials);

	for (unsigned int m = 0; m < scene->mNumMaterials; m++)
	{
		aiMaterial* material = scene->mMaterials[m];

		std::string mtrlname = std::string(material->GetName().C_Str());

		aiColor4D ambient;
		aiColor4D diffuse;
		aiColor4D specular;
		aiColor4D emission;
		float shiness;

		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_AMBIENT, &ambient)) {
		}
		else {
			ambient = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &diffuse)) {
		}
		else {
			diffuse = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
		}

		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_SPECULAR, &specular)) {
		}
		else {
			specular = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_EMISSIVE, &emission)) {
		}
		else {
			emission = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		if (AI_SUCCESS == aiGetMaterialFloat(material, AI_MATKEY_SHININESS, &shiness)) {
		}
		else {
			shiness = 0.0f;
		}

		std::vector<std::string> texpaths{};

		for (unsigned int t = 0; t < material->GetTextureCount(aiTextureType_DIFFUSE); t++)
		{
			aiString path{};

			if (AI_SUCCESS == material->Get(AI_MATKEY_TEXTURE(aiTextureType_DIFFUSE, t), path))
			{
				std::string texpath = std::string(path.C_Str());

				texpaths.push_back(texpath);
				if (auto tex = scene->GetEmbeddedTexture(path.C_Str())) 
				{

					std::unique_ptr<Texture> texture = std::make_unique<Texture>();

					bool sts = texture->LoadFromMemory(m_device, (unsigned char*)tex->pcData,tex->mWidth);	
					if (sts) {
						diffuseTextures[m] = std::move(texture);
					}

				}
				else 
				{
					std::unique_ptr<Texture> texture = std::make_unique<Texture>();
					std::string texname = texturedirectory + "/" + texpath;

					bool sts = texture->Load(m_device, texname.c_str());
					if (sts) {
						diffuseTextures[m] = std::move(texture);
					}

				}
			}
			else
			{
				std::unique_ptr<Texture> texture = std::make_unique<Texture>();
				diffuseTextures[m] = std::move(texture);
			}
		}

		AssimpMaterial mtrl{};

		mtrl.mtrlname = mtrlname;
		mtrl.ambient = ambient;
		mtrl.diffuse = diffuse;
		mtrl.specular = specular;
		mtrl.emission = emission;
		mtrl.shininess = shiness;

		if (texpaths.size() == 0)
			mtrl.diffusetexturename = "";
		else
			mtrl.diffusetexturename = texpaths[0];

		aiMaterials.push_back(mtrl);
	}
	return true;
}

bool ResourceManager::GetBone(const aiScene* pScene, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary, std::vector<std::vector<AssimpBONE>>& aiBonesPerMeshes, std::vector<std::vector<AssimpVERTEX>>& aiVertices, BoneNode& boneNodeTree)
{
	CreateEmptyBoneDictionary(pScene->mRootNode, aiBoneDictionary);

	unsigned int num = 0;
	for (auto& data : aiBoneDictionary)
	{
		data.second.idx = num;
		num++;
	}

	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		aiMesh* mesh = pScene->mMeshes[m];

		std::vector<AssimpBONE> BonesPerMesh = GetBonesPerMesh(mesh, aiBoneDictionary);

		aiBonesPerMeshes.emplace_back(BonesPerMesh);
	}

	SetBoneDataToVertices(aiVertices, aiBoneDictionary, aiBonesPerMeshes);

	Debug::Log(L"===============\n");
	CreateNodeTree(pScene->mRootNode, &boneNodeTree);

	return true;
}

bool ResourceManager::CreateEmptyBoneDictionary(aiNode* node, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary)
{
	AssimpBONE bone{};

	aiBoneDictionary[node->mName.C_Str()] = bone;

	for (unsigned int n = 0; n < node->mNumChildren; n++)
	{
		CreateEmptyBoneDictionary(node->mChildren[n], aiBoneDictionary);
	}
	return true;
}

std::vector<AssimpBONE> ResourceManager::GetBonesPerMesh(const aiMesh* mesh, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary)
{
	std::vector<AssimpBONE> bones;

	for (unsigned int bidx = 0; bidx < mesh->mNumBones; bidx++) {

		AssimpBONE bone{};

		bone.bonename = std::string(mesh->mBones[bidx]->mName.C_Str());

		bone.meshname = std::string(mesh->mBones[bidx]->mNode->mName.C_Str());

		bone.armaturename = std::string(mesh->mBones[bidx]->mArmature->mName.C_Str());

		bone.offsetMatrix = mesh->mBones[bidx]->mOffsetMatrix;

		bone.weights.clear();
		for (unsigned int widx = 0; widx < mesh->mBones[bidx]->mNumWeights; widx++) {

			WEIGHT w;
			w.meshname = bone.meshname;									
			w.bonename = bone.bonename;									

			w.weight = mesh->mBones[bidx]->mWeights[widx].mWeight;		
			w.vertexindex = mesh->mBones[bidx]->mWeights[widx].mVertexId;
			bone.weights.emplace_back(w);
		}

		bones.emplace_back(bone);

		aiBoneDictionary[mesh->mBones[bidx]->mName.C_Str()].offsetMatrix = mesh->mBones[bidx]->mOffsetMatrix;
	}

	return bones;
}

void ResourceManager::SetBoneDataToVertices(std::vector<std::vector<AssimpVERTEX>>& aiVertices, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary, std::vector<std::vector<AssimpBONE>>& aiBonesPerMeshes) {

	for (auto& vtbl : aiVertices) {
		for (auto& v : vtbl) {
			v.boneCount = 0;
			for (int b = 0; b < 4; b++) {
				v.boneIndex[b] = -1;
				v.boneWeight[b] = 0.0f;
				v.boneName[b] = "";
			}
		}
	}

	int subsetid = 0;
	for (auto& bones : aiBonesPerMeshes) {

		for (auto& bone : bones)
		{
			for (auto& w : bone.weights) {
				int& idx = aiVertices[subsetid][w.vertexindex].boneCount;

				if (idx >= 4) continue;
				aiVertices[subsetid][w.vertexindex].boneName[idx] = w.bonename;
				aiVertices[subsetid][w.vertexindex].boneWeight[idx] = w.weight;
				aiVertices[subsetid][w.vertexindex].boneIndex[idx] = aiBoneDictionary[w.bonename].idx;

				idx++;
			}
		}
		subsetid++;
	}
}

void ResourceManager::CreateNodeTree(aiNode* node, BoneNode* ptree) {

	ptree->nodeName = std::string(node->mName.C_Str());
	ptree->bindLocal = aiToXMFloat4x4(node->mTransformation);
	std::wstring wsrt(ptree->nodeName.begin(), ptree->nodeName.end());
	Debug::Log(wsrt + L"\n");
	for (unsigned int n = 0; n < node->mNumChildren; n++)
	{
		std::unique_ptr<BoneNode> pchild = std::make_unique<BoneNode>();
		pchild->m_parent = ptree;
		ptree->Addchild(std::move(pchild));
		CreateNodeTree(node->mChildren[n], ptree->m_children[n].get());
	}
}
