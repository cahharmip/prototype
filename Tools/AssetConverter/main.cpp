// AssetConverter: FBX in, the game's own data files out. The only place assimp lives: the game and the editor load
// only .model / .anim, and the editor's Import button runs this tool.
//   AssetConverter.exe --anim <in.fbx> <out.anim>     the first animation of the FBX -> a data-only .anim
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

	template <class T> void Write(std::ofstream& out, const T& v) { out.write(reinterpret_cast<const char*>(&v), sizeof(T)); }
	template <class T> void WriteVector(std::ofstream& out, const std::vector<T>& v)
	{
		Write(out, (uint32_t)v.size());
		out.write(reinterpret_cast<const char*>(v.data()), (std::streamsize)(sizeof(T) * v.size()));
	}

	std::string Utf8(const std::wstring& w)
	{
		if (w.empty()) return {};
		const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
		std::string s(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
		return s;
	}

	int ConvertAnimation(const std::filesystem::path& fbx, const std::filesystem::path& anim)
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
		fs::create_directories(anim.parent_path(), ec);
		std::ofstream out(anim, std::ios::binary | std::ios::trunc);
		if (!out) { fprintf(stderr, "could not write %s\n", Utf8(anim.wstring()).c_str()); return 4; }
		Write(out, a->mDuration / ticksPerSecond);
		Write(out, (uint32_t)a->mNumChannels);
		for (unsigned int c = 0; c < a->mNumChannels; ++c)
		{
			const aiNodeAnim* ch = a->mChannels[c];
			const std::string name = ch->mNodeName.C_Str();
			Write(out, (uint32_t)name.size());
			out.write(name.data(), (std::streamsize)name.size());
			std::vector<VectorKey> positions, scales;
			std::vector<QuatKey> rotations;
			for (unsigned int k = 0; k < ch->mNumPositionKeys; ++k)
			{
				const aiVectorKey& key = ch->mPositionKeys[k];
				positions.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z } });
			}
			for (unsigned int k = 0; k < ch->mNumRotationKeys; ++k)
			{
				const aiQuatKey& key = ch->mRotationKeys[k];
				rotations.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w } });
			}
			for (unsigned int k = 0; k < ch->mNumScalingKeys; ++k)
			{
				const aiVectorKey& key = ch->mScalingKeys[k];
				scales.push_back({ key.mTime / ticksPerSecond, { key.mValue.x, key.mValue.y, key.mValue.z } });
			}
			WriteVector(out, positions);
			WriteVector(out, rotations);
			WriteVector(out, scales);
		}
		if (!out) { fprintf(stderr, "writing %s failed\n", Utf8(anim.wstring()).c_str()); return 4; }
		printf("wrote %s: %.3f s, %u bones\n", Utf8(anim.wstring()).c_str(), a->mDuration / ticksPerSecond, a->mNumChannels);
		return 0;
	}
}

int wmain(int argc, wchar_t** argv)
{
	if (argc == 4 && std::wstring(argv[1]) == L"--anim") return ConvertAnimation(argv[2], argv[3]);
	fprintf(stderr, "usage: AssetConverter.exe --anim <in.fbx> <out.anim>\n");
	return 1;
}
