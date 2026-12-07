#pragma once
#include <vector>
#include <numeric>
#include <random>
#include <algorithm>
#include <cmath>

struct PerlinConfig
{
	float scale = 10.0f;
	float amplitude = 1.0f;
	int octaves = 4;
	float persistence = 0.5f;
	float lacunarity = 2.0f;
	float offset = 0.0f;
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
