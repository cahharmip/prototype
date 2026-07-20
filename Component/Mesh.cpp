#include "Mesh.h"
#include "../Core/ResourceManager.h"

bool Mesh::Load(std::string filename, std::string texturedirectory)
{
	std::vector<SubMesh> subMeshs{};
	std::vector< std::vector<AssimpVERTEX>> vertices{};
	std::vector<std::vector<unsigned int>> indices{};
	std::vector<AssimpMaterial> materials{};
	std::vector<std::unique_ptr<Texture>> embededtextures{};

	// assimpを使用してモデルデータを取得
	ResourceManager::GetInstance().LoadModel(filename, texturedirectory);

	subMeshs = ResourceManager::GetInstance().GetSubsets();	
	vertices = ResourceManager::GetInstance().GetVertices();
	indices = ResourceManager::GetInstance().GetIndices();	
	materials = ResourceManager::GetInstance().GetMaterials();
	m_texture = ResourceManager::GetInstance().GetDiffuseTextures();

	for (const auto& mv : vertices)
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

			m_vertices.emplace_back(vertex);
		}
	}

	// インデックスデータ作成
	UINT base = 0;
	for (size_t m = 0; m < indices.size(); m++) 
	{
		for (auto& index : indices[m])
		{
			m_indices.emplace_back(index + base);
		}
		base += (UINT)vertices[m].size(); 
	}

	// サブセットデータ作成
	for (const auto& sub : subMeshs)
	{
		SubMesh subMesh{};
		subMesh.vertexBase = sub.vertexBase;
		subMesh.vertexNum = sub.vertexNum;
		subMesh.indexBase = sub.indexBase;
		subMesh.indexNum = sub.indexNum;
		subMesh.mtrlname = sub.mtrlname;
		subMesh.materialindex = sub.materialindex;					//	マテリアル配列のインデックス
		m_subMeshs.emplace_back(subMesh);
	}

	// マテリアルデータ作成(表示のための)
	for (const auto& m : materials)
	{
		AssimpMaterial material{};
		material.ambient  = {m.ambient.r,  m.ambient.g,  m.ambient.b,   m.ambient.a};
		material.diffuse  = {m.diffuse.r,  m.diffuse.g,  m.diffuse.b,   m.diffuse.a};
		material.specular = {m.specular.r, m.specular.g, m.specular.b, m.specular.a};
		material.emission = {m.emission.r, m.emission.g, m.emission.b, m.emission.a};
		material.shininess = m.shininess;
		if (m.diffusetexturename.empty())
		{
			material.textureEnable = false;
			m_diffusetexturenames.emplace_back("");
		}
		else
		{
			material.textureEnable = true;
			m_diffusetexturenames.emplace_back(m.diffusetexturename);
		}

		m_assimp_materials.emplace_back(material);
	}
	return true;
}

void Mesh::SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
	m_vertices.assign(vertices, vertices + vertexCount);
	m_indices.assign(indices, indices + indexCount);
}

void Mesh::Init(ID3D11Device* device)
{
	// Create Vertex Buffer -> Canvas for draw vertex
	D3D11_BUFFER_DESC vbuffer_desc;
	ZeroMemory(&vbuffer_desc, sizeof(vbuffer_desc));

	vbuffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vbuffer_desc.ByteWidth = sizeof(VERTEX) * (UINT) m_vertices.size();
	vbuffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbuffer_desc.CPUAccessFlags = 0;

	D3D11_SUBRESOURCE_DATA vData = {};
	ZeroMemory(&vData, sizeof(D3D11_SUBRESOURCE_DATA));
	vData.pSysMem = m_vertices.data();

	HRESULT hr = device->CreateBuffer(&vbuffer_desc, &vData, m_pVBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Mesh: Create vertex Buffer failed", L"Error", MB_OK);
	}

	// Create Index Buffer -> Canvas to identify how to draw the 3D object
	CD3D11_BUFFER_DESC iDesc = {};
	ZeroMemory(&iDesc, sizeof(CD3D11_BUFFER_DESC));
	iDesc.Usage = D3D11_USAGE_DEFAULT;
	iDesc.ByteWidth = sizeof(UINT) * (UINT)m_indices.size();
	iDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA iData;
	ZeroMemory(&iData, sizeof(D3D11_SUBRESOURCE_DATA));
	iData.pSysMem = m_indices.data();
	iData.SysMemPitch = 0;
	iData.SysMemSlicePitch = 0;

	hr = device->CreateBuffer(
		&iDesc,
		&iData,
		m_pIBuffer.GetAddressOf()
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Mesh: Create index Buffer failed", L"Error", MB_OK);
	}

	m_material = std::make_unique<Material>();
}

void Mesh::Draw(ID3D11DeviceContext* context) const
{
	// bind shader pair + b2 (shininess) from material
	if (m_material) m_material->Bind(context);
	
	if (m_texture.size() > 0)
	{
		for (auto& tex : m_texture)
		{
			tex->Bind(context, 0);
		}
	}
	else
	{
		ID3D11ShaderResourceView* nullSRV = nullptr;
		context->PSSetShaderResources(0, 1, &nullSRV);
	}

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, m_pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->DrawIndexed((UINT)m_indices.size(), 0, 0);
}