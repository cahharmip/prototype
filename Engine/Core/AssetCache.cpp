#include "AssetCache.h"
#include <fstream>

namespace
{
	constexpr uint32_t kMaxCount = 100000;
	constexpr uint32_t kMaxBigCount = 64u * 1024u * 1024u;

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
	if (!in) return false;
	in.peek();
	if (!in.eof()) return false;

	out.CreateFromChannels(std::move(channels), seconds, bindMesh);
	return true;
}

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

	if (!in) return false;
	in.peek();
	return in.eof();
}
