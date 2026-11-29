#include "AssetCache.h"
#include <fstream>

// .anim layout (written by the animation editor, data only):
//   double  clip seconds
//   uint32  channel count
//   per channel:
//     uint32 length + chars                bone name
//     uint32 count  + VectorKey[count]     positions   (raw struct bytes)
//     uint32 count  + QuatKey[count]       rotations
//     uint32 count  + VectorKey[count]     scales
namespace
{
	constexpr uint32_t kMaxCount = 100000; // a broken count must not try to allocate gigabytes
	constexpr uint32_t kMaxBigCount = 64u * 1024u * 1024u; // vertex / index / image-byte arrays (the arena has 468k vertices)

	template <class T> void Read(std::ifstream& in, T& v) { in.read(reinterpret_cast<char*>(&v), sizeof(T)); }

	template <class T> void ReadVector(std::ifstream& in, std::vector<T>& v, uint32_t maxCount = kMaxCount)
	{
		uint32_t count = 0;
		Read(in, count);
		if (!in || count > maxCount) { in.setstate(std::ios::failbit); return; }
		v.resize(count);
		in.read(reinterpret_cast<char*>(v.data()), (std::streamsize)(sizeof(T) * count));
	}

	void ReadString(std::ifstream& in, std::string& s)
	{
		uint32_t length = 0;
		Read(in, length);
		if (!in || length > 1024) { in.setstate(std::ios::failbit); return; }
		s.resize(length);
		in.read(s.data(), length);
	}

	void ReadNode(std::ifstream& in, BoneNode& node, BoneNode* parent)
	{
		uint32_t childCount = 0;
		ReadString(in, node.nodeName);
		Read(in, node.bindLocal);
		Read(in, childCount);
		if (!in || childCount > kMaxCount) { in.setstate(std::ios::failbit); return; }
		node.m_parent = parent;
		for (uint32_t i = 0; i < childCount && in; ++i)
		{
			std::unique_ptr<BoneNode> child = std::make_unique<BoneNode>();
			ReadNode(in, *child, &node);
			node.Addchild(std::move(child));
		}
	}
}

bool AssetCache::ReadAnimationSeconds(const std::string& animPath, double& outSeconds)
{
	std::ifstream in(animPath, std::ios::binary);
	double seconds = 0.0;
	Read(in, seconds);
	if (!in) return false;
	outSeconds = seconds;
	return true;
}

bool AssetCache::ReadAnimationFile(const std::string& animPath, AnimationData& out, const MeshData* bindMesh)
{
	std::ifstream in(animPath, std::ios::binary);
	double seconds = 0.0;
	uint32_t count = 0;
	Read(in, seconds);
	Read(in, count);
	if (!in || count > kMaxCount) return false;

	std::vector<BoneChannel> channels(count);
	for (BoneChannel& ch : channels)
	{
		ReadString(in, ch.boneName);
		ReadVector(in, ch.positions);
		ReadVector(in, ch.rotations);
		ReadVector(in, ch.scales);
	}
	// once a read runs past the end the stream fails and every later read does nothing: this one check covers them all
	if (!in) return false;
	in.peek();
	if (!in.eof()) return false; // bytes left over = not this layout

	out.CreateFromChannels(std::move(channels), seconds, bindMesh); // bakes the frames the same way the FBX path does
	return true;
}

// .model layout (asset_pipeline_playground --convert-model, data only; static AND skinned models):
//   uint32 count + VERTEX[count]     vertices (raw struct bytes)
//   uint32 count + uint32[count]     indices (global: already offset by each submesh's vertex base)
//   uint32 count, per submesh:       int32 material index, uint32 index base, uint32 index count
//   uint32 count, per material:      uint32 byte count + bytes = the image file as stored (png / jpg), 0 = no texture
//   uint32 count, per bone:          string key, int32 idx, string bonename / meshname / armaturename,
//                                    XMFLOAT4X4 matrix, animationMatrix, offsetMatrix   (0 bones = a static model)
//   node tree, depth first:          string name, XMFLOAT4X4 bindLocal, uint32 child count, then each child
// Bone::weights is not stored: nothing reads it after the import (the vertices already carry index + weight).
bool AssetCache::ReadModelFile(const std::string& modelPath, MeshData& out, std::vector<std::vector<unsigned char>>& outTextureBytes)
{
	std::ifstream in(modelPath, std::ios::binary);
	ReadVector(in, out.vertices, kMaxBigCount);
	ReadVector(in, out.indices, kMaxBigCount);

	uint32_t count = 0;
	Read(in, count);
	if (!in || count > kMaxCount) return false;
	out.subMeshs.resize(count);
	for (SubMesh& sub : out.subMeshs)
	{
		int32_t material = 0;
		uint32_t indexBase = 0, indexNum = 0;
		Read(in, material);
		Read(in, indexBase);
		Read(in, indexNum);
		sub.materialindex = material;
		sub.indexBase = indexBase;
		sub.indexNum = indexNum;
	}

	Read(in, count);
	if (!in || count > kMaxCount) return false;
	outTextureBytes.resize(count);
	for (std::vector<unsigned char>& bytes : outTextureBytes) ReadVector(in, bytes, kMaxBigCount);

	Read(in, count);
	if (!in || count > kMaxCount) return false;
	out.boneDictionary.reserve(count);
	for (uint32_t i = 0; i < count && in; ++i)
	{
		std::string key;
		Bone bone{};
		int32_t idx = 0;
		ReadString(in, key);
		Read(in, idx);
		ReadString(in, bone.bonename);
		ReadString(in, bone.meshname);
		ReadString(in, bone.armaturename);
		Read(in, bone.matrix);
		Read(in, bone.animationMatrix);
		Read(in, bone.offsetMatrix);
		bone.idx = idx;
		out.boneDictionary.emplace(std::move(key), std::move(bone));
	}
	ReadNode(in, out.boneTree, nullptr);

	// same as the .anim reader: one check after all reads, then nothing may be left over
	if (!in) return false;
	in.peek();
	return in.eof();
}
