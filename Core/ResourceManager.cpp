#include "ResourceManager.h"
#include <iostream>

ResourceManager* ResourceManager::m_instance = nullptr;

void ResourceManager::Init(ID3D11Device* device)
{
	if (m_instance == nullptr)	m_instance = new ResourceManager(device);
}

ResourceManager& ResourceManager::GetInstance()
{
	return *m_instance;
}

bool ResourceManager::LoadModel(std::string filepath, std::string textureDirectory)
{
	Assimp::Importer importer;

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
		return false;
	}

	// 読み込み領域をクリア
	g_vertices.clear();		
	g_indices.clear();		
	g_materials.clear();	
	g_diffuseTextures.clear();
	g_subMeshs.clear();
	g_BoneDictionary.clear();
	g_BonesPerMeshes.clear();

	// マテリアル情報取得
	GetMaterialData(scene, textureDirectory);

	g_vertices.resize(scene->mNumMeshes);

	for (unsigned int m = 0; m < scene->mNumMeshes; m++)
	{
		aiMesh* mesh = scene->mMeshes[m];

		// メッシュ名取得
		std::string meshname = std::string(mesh->mName.C_Str());

		//　頂点数分ループ
		for (unsigned int vidx = 0; vidx < mesh->mNumVertices; vidx++)
		{
			// 頂点データ
			AssimpVERTEX	v{};
			v.meshname = meshname;		// メッシュ名セット

			// 座標		
			v.pos = mesh->mVertices[vidx];

			// この頂点が使用しているマテリアルのインデックス番号（メッシュ内の）
			// を使用してマテリアル名をセット
			v.materialindex = mesh->mMaterialIndex;

			v.mtrlname = g_materials[mesh->mMaterialIndex].mtrlname;

			// 法線あり？
			if (mesh->HasNormals()) {
				v.normal = mesh->mNormals[vidx];
			}
			else
			{
				v.normal = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			// 頂点カラー？（０番目）
			if (mesh->HasVertexColors(0)) {
				v.color = mesh->mColors[0][vidx];
			}
			else
			{
				v.color = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
			}

			// テクスチャあり？（０番目）
			if (mesh->HasTextureCoords(0)) {
				v.uv = mesh->mTextureCoords[0][vidx];
			}
			else
			{
				v.uv = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			// 頂点データを追加
			g_vertices[m].push_back(v);
		}
	}

	// メッシュ数文ループ
	// インデックスデータ作成
	g_indices.resize(scene->mNumMeshes);
	for (unsigned int m = 0; m < scene->mNumMeshes; m++)
	{
		aiMesh* mesh = scene->mMeshes[m];

		// メッシュ名取得
		std::string meshname = std::string(mesh->mName.C_Str());

		// インデックス数分ループ
		for (unsigned int fidx = 0; fidx < mesh->mNumFaces; fidx++)
		{
			aiFace face = mesh->mFaces[fidx];

			//				assert(face.mNumIndices == 3);	// 三角形のみ対応   car000.x　対応
			assert(face.mNumIndices <= 3);	// 三角形以下であればOK（縮退ポリゴン）

			// インデックスデータを追加
			for (unsigned int i = 0; i < face.mNumIndices; i++)
			{
				g_indices[m].push_back(face.mIndices[i]);
			}
		}
	}

	// サブセット情報を生成
	g_subMeshs.resize(scene->mNumMeshes);
	for (unsigned int m = 0; m < g_subMeshs.size(); m++)
	{
		g_subMeshs[m].indexNum = static_cast<unsigned int>(g_indices[m].size());
		g_subMeshs[m].vertexNum = static_cast<unsigned int>(g_vertices[m].size());
		g_subMeshs[m].vertexBase = 0;
		g_subMeshs[m].indexBase = 0;
		g_subMeshs[m].meshname = g_vertices[m][0].meshname;
		g_subMeshs[m].mtrlname = g_vertices[m][0].mtrlname;
		g_subMeshs[m].materialindex = g_vertices[m][0].materialindex;
	}

	// サブセット情報を相対的なものにする	
	for (int m = 0; m < g_subMeshs.size(); m++)
	{
		// 頂点バッファのベースを計算
		g_subMeshs[m].vertexBase = 0;
		for (int i = m - 1; i >= 0; i--) {
			g_subMeshs[m].vertexBase += g_subMeshs[i].vertexNum;
		}

		// インデックスバッファのベースを計算
		g_subMeshs[m].indexBase = 0;
		for (int i = m - 1; i >= 0; i--) {
			g_subMeshs[m].indexBase += g_subMeshs[i].indexNum;
		}
	}

	// ボーン情報取得	
	GetBone(scene);

	return true;
}

std::vector<SubMesh> ResourceManager::GetSubsets()
{
	return g_subMeshs;
}

std::vector<std::vector<AssimpVERTEX>> ResourceManager::GetVertices()
{
	return g_vertices;
}

std::vector<std::vector<unsigned int>> ResourceManager::GetIndices()
{
	return g_indices;
}

std::vector<AssimpMaterial> ResourceManager::GetMaterials()
{
	return g_materials;
}

std::vector<std::unique_ptr<Texture>> ResourceManager::GetDiffuseTextures()
{
	return std::move(g_diffuseTextures);
}

std::unordered_map<std::string, AssimpBONE> ResourceManager::GetBoneDictionary()
{
	return g_BoneDictionary;
}

CTreeNode<std::string> ResourceManager::GetBoneNameTree()
{
	return std::move(g_AssimpNodeNameTree);
}

bool ResourceManager:: GetMaterialData(const aiScene* scene, std::string texturedirectory)
{
	// マテリアル数分テクスチャ格納エリアを用意する
	g_diffuseTextures.resize(scene->mNumMaterials);

	// マテリアル数文ループ
	for (unsigned int m = 0; m < scene->mNumMaterials; m++)
	{
		aiMaterial* material = scene->mMaterials[m];

		// マテリアル名取得
		std::string mtrlname = std::string(material->GetName().C_Str());
		std::cout << mtrlname << std::endl;

		// マテリアル情報
		aiColor4D ambient;
		aiColor4D diffuse;
		aiColor4D specular;
		aiColor4D emission;
		float shiness;

		// アンビエント
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_AMBIENT, &ambient)) {
		}
		else {
			ambient = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// ディフューズ
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &diffuse)) {
		}
		else {
			diffuse = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
		}

		// スペキュラ
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_SPECULAR, &specular)) {
		}
		else {
			specular = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// エミッション
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_EMISSIVE, &emission)) {
		}
		else {
			emission = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// シャイネス
		if (AI_SUCCESS == aiGetMaterialFloat(material, AI_MATKEY_SHININESS, &shiness)) {
		}
		else {
			shiness = 0.0f;
		}

		// このマテリアルに紐づいているディフューズテクスチャ数分ループ
		std::vector<std::string> texpaths{};

		for (unsigned int t = 0; t < material->GetTextureCount(aiTextureType_DIFFUSE); t++)
		{
			aiString path{};

			// t番目のテクスチャパス取得
			if (AI_SUCCESS == material->Get(AI_MATKEY_TEXTURE(aiTextureType_DIFFUSE, t), path))
			{
				// テクスチャパス取得
				std::string texpath = std::string(path.C_Str());
				std::cout << texpath << std::endl;

				texpaths.push_back(texpath);
				// 内蔵テクスチャかどうかを判断する
				if (auto tex = scene->GetEmbeddedTexture(path.C_Str())) 
				{

					std::unique_ptr<Texture> texture = std::make_unique<Texture>();

					// 内蔵テクスチャの場合
					bool sts = texture->LoadFromMemory(m_device, (unsigned char*)tex->pcData,tex->mWidth);	
					if (sts) {
						g_diffuseTextures[m] = std::move(texture);
					}
					std::cout << "Embedded" << std::endl;

				}
				else 
				{
					std::unique_ptr<Texture> texture = std::make_unique<Texture>();
					std::string texname = texturedirectory + "/" + texpath;

					bool sts = texture->Load(m_device, texname.c_str());
					if (sts) {
						g_diffuseTextures[m] = std::move(texture);
					}

					std::cout << "other Embedded" << std::endl;
				}
			}
			else
			{
				std::unique_ptr<Texture> texture = std::make_unique<Texture>();
				g_diffuseTextures[m] = std::move(texture);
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

		g_materials.push_back(mtrl);
	}
	return true;
}

bool ResourceManager::GetBone(const aiScene* pScene)
{
	CreateEmptyBoneDictionary(pScene->mRootNode);

	unsigned int num = 0;
	for (auto& data : g_BoneDictionary)
	{
		data.second.idx = num;
		num++;
	}

	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		aiMesh* mesh = pScene->mMeshes[m];

		std::vector<AssimpBONE> BonesPerMesh = GetBonesPerMesh(mesh);
		g_BonesPerMeshes.emplace_back(BonesPerMesh);
	}

	SetBoneDataToVertices();

	CreateNodeTree(pScene->mRootNode, &g_AssimpNodeNameTree);
	return true;
}

bool ResourceManager::CreateEmptyBoneDictionary(aiNode* node)
{
	AssimpBONE bone{};

	g_BoneDictionary[node->mName.C_Str()] = bone;

	std::cout << node->mName.C_Str() << std::endl;

	for (unsigned int n = 0; n < node->mNumChildren; n++)
	{
		CreateEmptyBoneDictionary(node->mChildren[n]);
	}
	return true;
}

std::vector<AssimpBONE> ResourceManager::GetBonesPerMesh(const aiMesh* mesh)
{
	std::vector<AssimpBONE> bones;

	for (unsigned int bidx = 0; bidx < mesh->mNumBones; bidx++) {

		AssimpBONE bone{};

		bone.bonename = std::string(mesh->mBones[bidx]->mName.C_Str());

		bone.meshname = std::string(mesh->mBones[bidx]->mNode->mName.C_Str());

		bone.armaturename = std::string(mesh->mBones[bidx]->mArmature->mName.C_Str());

		std::cout << bone.bonename
			<< "(" << bone.meshname << ")"
			<< "(" << bone.armaturename << ")"
			<< std::endl;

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

		g_BoneDictionary[mesh->mBones[bidx]->mName.C_Str()].offsetMatrix = mesh->mBones[bidx]->mOffsetMatrix;
	}

	return bones;
}

void ResourceManager::SetBoneDataToVertices() {

	for (auto& vtbl : g_vertices) {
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
	for (auto& bones : g_BonesPerMeshes) {

		for (auto& bone : bones)
		{
			for (auto& w : bone.weights) {
				int& idx = g_vertices[subsetid][w.vertexindex].boneCount;

				if (idx >= 4) continue;
				g_vertices[subsetid][w.vertexindex].boneName[idx] = w.bonename;	// ボーン名をセット
				g_vertices[subsetid][w.vertexindex].boneWeight[idx] = w.weight;	// weight値をセット
				g_vertices[subsetid][w.vertexindex].boneIndex[idx] = g_BoneDictionary[w.bonename].idx;

				idx++;
			}
		}
		subsetid++;
	}
}

void ResourceManager::CreateNodeTree(aiNode* node, CTreeNode<std::string>* ptree) {

	ptree->m_nodedata = std::string(node->mName.C_Str());

	for (unsigned int n = 0; n < node->mNumChildren; n++)
	{
		std::unique_ptr<CTreeNode<std::string>> pchild = std::make_unique<CTreeNode<std::string>>();
		pchild->m_parent = ptree;
		ptree->Addchild(std::move(pchild));
		CreateNodeTree(node->mChildren[n], ptree->m_children[n].get());
	}
}
