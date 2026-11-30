// AssetConverter: FBX in, the game's own data files out. The only place assimp lives: the game and the editor load
// only .model / .anim, and the editor's Import button runs this tool.
//   AssetConverter.exe --anim <in.fbx> <out.anim> [--in-place]   the first animation of the FBX -> a data-only .anim
//   AssetConverter.exe --in-place <file.anim>                      an existing .anim made in place (rewritten)
// In place: the hips bone keeps its height keys (a crouch, a hop) but stays over its first frame's spot, so the clip
// no longer carries the body across the floor (the game moves the body itself).
// Exit code 0 = written; otherwise the reason is printed on stderr (the editor shows it).
//
// .anim layout (Engine/Core/AssetCache.cpp, ReadAnimationFile reads it):
//   double  clip seconds
//   uint32  channel count
//   per channel: uint32 length + chars (bone name), then uint32 count + raw keys for positions, rotations, scales
// The keys are the FBX's own, in seconds (key time / ticks per second, 30 when the file gives none): the same
// conversion the asset_pipeline_playground used for every clip the game already has.
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	struct Float3 { float x, y, z; };
	struct Float4 { float x, y, z, w; };
	// the game's VectorKey / QuatKey (Engine/Component/AnimationData.h): written as raw struct bytes, so same layout
	struct VectorKey { double time; Float3 value; };
	struct QuatKey { double time; Float4 value; };
	struct Channel { std::string name; std::vector<VectorKey> positions; std::vector<QuatKey> rotations; std::vector<VectorKey> scales; };

	template <class T> void Write(std::ofstream& out, const T& v) { out.write(reinterpret_cast<const char*>(&v), sizeof(T)); }
	template <class T> void WriteVector(std::ofstream& out, const std::vector<T>& v)
	{
		Write(out, (uint32_t)v.size());
		out.write(reinterpret_cast<const char*>(v.data()), (std::streamsize)(sizeof(T) * v.size()));
	}
	template <class T> bool ReadVector(std::ifstream& in, std::vector<T>& v)
	{
		uint32_t count = 0;
		in.read(reinterpret_cast<char*>(&count), sizeof(count));
		if (!in || count > 100000) return false;
		v.resize(count);
		in.read(reinterpret_cast<char*>(v.data()), (std::streamsize)(sizeof(T) * count));
		return (bool)in;
	}

	std::string Utf8(const std::wstring& w)
	{
		if (w.empty()) return {};
		const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
		std::string s(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
		return s;
	}

	// the root of a Mixamo-style skeleton: "Hips" or "<prefix>:Hips"
	bool IsHips(const std::string& name)
	{
		const std::string tail = "Hips";
		if (name == tail) return true;
		return name.size() > tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0 && name[name.size() - tail.size() - 1] == ':';
	}
	// horizontal travel removed: every hips position key keeps its height (y) and takes the first key's x and z
	int MakeInPlace(std::vector<Channel>& channels)
	{
		int pinned = 0;
		for (Channel& ch : channels)
		{
			if (!IsHips(ch.name) || ch.positions.empty()) continue;
			const Float3 first = ch.positions.front().value;
			for (VectorKey& k : ch.positions) { k.value.x = first.x; k.value.z = first.z; }
			++pinned;
		}
		return pinned;
	}

	bool WriteAnim(const std::filesystem::path& anim, double seconds, const std::vector<Channel>& channels)
	{
		std::error_code ec;
		std::filesystem::create_directories(anim.parent_path(), ec);
		std::ofstream out(anim, std::ios::binary | std::ios::trunc);
		if (!out) return false;
		Write(out, seconds);
		Write(out, (uint32_t)channels.size());
		for (const Channel& ch : channels)
		{
			Write(out, (uint32_t)ch.name.size());
			out.write(ch.name.data(), (std::streamsize)ch.name.size());
			WriteVector(out, ch.positions);
			WriteVector(out, ch.rotations);
			WriteVector(out, ch.scales);
		}
		return (bool)out;
	}

	bool ReadAnim(const std::filesystem::path& anim, double& seconds, std::vector<Channel>& channels)
	{
		std::ifstream in(anim, std::ios::binary);
		uint32_t count = 0;
		in.read(reinterpret_cast<char*>(&seconds), sizeof(seconds));
		in.read(reinterpret_cast<char*>(&count), sizeof(count));
		if (!in || count > 100000) return false;
		channels.resize(count);
		for (Channel& ch : channels)
		{
			uint32_t length = 0;
			in.read(reinterpret_cast<char*>(&length), sizeof(length));
			if (!in || length > 1024) return false;
			ch.name.resize(length);
			in.read(ch.name.data(), length);
			if (!ReadVector(in, ch.positions) || !ReadVector(in, ch.rotations) || !ReadVector(in, ch.scales)) return false;
		}
		in.peek();
		return in.eof(); // bytes left over = not this layout
	}

	int ConvertAnimation(const std::filesystem::path& fbx, const std::filesystem::path& anim, bool inPlace)
	{
		namespace fs = std::filesystem;
		if (!fs::is_regular_file(fbx)) { fprintf(stderr, "no file: %s\n", Utf8(fbx.wstring()).c_str()); return 2; }
		// assimp opens files with narrow paths: a path with non-ASCII letters (the project folder) goes through a copy
		fs::path read = fbx;
		bool ascii = true;
		for (wchar_t c : fbx.wstring()) if (c > 127) ascii = false;
		std::error_code ec;
		if (!ascii)
		{
			read = fs::temp_directory_path(ec) / "asset_converter_input.fbx";
			fs::copy_file(fbx, read, fs::copy_options::overwrite_existing, ec);
			if (ec) { fprintf(stderr, "could not copy the FBX to a temporary file: %s\n", ec.message().c_str()); return 2; }
		}

		// the same import flags the playground used for every clip, so a clip converted here matches the old ones
		const unsigned int flags = aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_CalcTangentSpace | aiProcess_GenNormals |
			aiProcess_PopulateArmatureData | aiProcess_FlipWindingOrder | aiProcess_LimitBoneWeights;
		Assimp::Importer importer;
		const aiScene* scene = importer.ReadFile(read.string(), flags);
		if (!ascii) fs::remove(read, ec);
		if (scene == nullptr) { fprintf(stderr, "assimp could not read it: %s\n", importer.GetErrorString()); return 3; }
		if (scene->mNumAnimations == 0) { fprintf(stderr, "the FBX holds no animation\n"); return 3; }

		const aiAnimation* a = scene->mAnimations[0];
		const double ticksPerSecond = a->mTicksPerSecond > 0.0 ? a->mTicksPerSecond : 30.0;
		std::vector<Channel> channels;
		for (unsigned int c = 0; c < a->mNumChannels; ++c)
		{
			const aiNodeAnim* ch = a->mChannels[c];
			Channel out;
			out.name = ch->mNodeName.C_Str();
			for (unsigned int k = 0; k < ch->mNumPositionKeys; ++k)
			{
				const aiVectorKey& key = ch->mPositionKeys[k];
				out.positions.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z } });
			}
			for (unsigned int k = 0; k < ch->mNumRotationKeys; ++k)
			{
				const aiQuatKey& key = ch->mRotationKeys[k];
				out.rotations.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w } });
			}
			for (unsigned int k = 0; k < ch->mNumScalingKeys; ++k)
			{
				const aiVectorKey& key = ch->mScalingKeys[k];
				out.scales.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z } });
			}
			channels.push_back(std::move(out));
		}
		if (inPlace && MakeInPlace(channels) == 0) { fprintf(stderr, "in place: the clip has no Hips bone to pin\n"); return 5; }
		if (!WriteAnim(anim, a->mDuration / ticksPerSecond, channels)) { fprintf(stderr, "could not write %s\n", Utf8(anim.wstring()).c_str()); return 4; }
		printf("wrote %s: %.3f s, %u bones%s\n", Utf8(anim.wstring()).c_str(), a->mDuration / ticksPerSecond, a->mNumChannels, inPlace ? ", in place" : "");
		return 0;
	}
}

int wmain(int argc, wchar_t** argv)
{
	if ((argc == 4 || argc == 5) && std::wstring(argv[1]) == L"--anim")
		return ConvertAnimation(argv[2], argv[3], argc == 5 && std::wstring(argv[4]) == L"--in-place");
	if (argc == 3 && std::wstring(argv[1]) == L"--in-place")
	{
		double seconds = 0.0;
		std::vector<Channel> channels;
		if (!ReadAnim(argv[2], seconds, channels)) { fprintf(stderr, "not a .anim this tool can read\n"); return 3; }
		if (MakeInPlace(channels) == 0) { fprintf(stderr, "in place: the clip has no Hips bone to pin\n"); return 5; }
		if (!WriteAnim(argv[2], seconds, channels)) { fprintf(stderr, "could not rewrite the file\n"); return 4; }
		printf("made in place: %s\n", Utf8(argv[2]).c_str());
		return 0;
	}
	fprintf(stderr, "usage: AssetConverter.exe --anim <in.fbx> <out.anim> [--in-place]  |  --in-place <file.anim>\n");
	return 1;
}
