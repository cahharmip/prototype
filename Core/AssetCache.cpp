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

	template <class T> void Read(std::ifstream& in, T& v) { in.read(reinterpret_cast<char*>(&v), sizeof(T)); }

	template <class T> void ReadVector(std::ifstream& in, std::vector<T>& v)
	{
		uint32_t count = 0;
		Read(in, count);
		if (!in || count > kMaxCount) { in.setstate(std::ios::failbit); return; }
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
