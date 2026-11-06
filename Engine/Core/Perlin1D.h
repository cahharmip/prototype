#pragma once
#include <vector>
#include <numeric>
#include <random>
#include <algorithm>
#include <cmath>

// Ported from the GP11 shooting game (system/Perlin1D). Smooth 1D noise for camera shake:
// unlike sin/cos it never repeats a pattern, so a shake reads as a real impact instead of a wobble.
struct PerlinConfig
{
	float scale = 10.0f;      // base frequency (how fast the wave changes). GP11 hard-coded 10 and never read this field.
	float amplitude = 1.0f;   // not used by octaveNoise (the caller multiplies), kept from GP11
	int octaves = 4;          // how many waves are layered
	float persistence = 0.5f; // each next wave is this much weaker
	float lacunarity = 2.0f;  // each next wave is this much faster
	float offset = 0.0f;      // not used, kept from GP11
};

class Perlin1D
{
public:
	Perlin1D(unsigned int seed = 1234)
	{
		p.resize(256);
		std::iota(p.begin(), p.end(), 0);
		std::mt19937 engine(seed);
		std::shuffle(p.begin(), p.end(), engine);
		p.insert(p.end(), p.begin(), p.end());
	}

	// Several frequencies layered into natural (fractal) noise, -1..1
	float octaveNoise(float x, const PerlinConfig& config) const;

private:
	float noise(float x) const
	{
		int X = (int)std::floor(x) & 255;
		x -= std::floor(x);
		float u = fade(x);
		return lerp(u, grad(p[X], x), grad(p[X + 1], x - 1));
	}

	static float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
	static float lerp(float t, float a, float b) { return a + t * (b - a); }
	static float grad(int hash, float x) { return (hash & 1) ? x : -x; }

	std::vector<int> p;
};
