#include "Perlin1D.h"

float Perlin1D::octaveNoise(float x, const PerlinConfig& config) const
{
	float total = 0.0f;
	float frequency = config.scale; // GP11 used a hard-coded 10 here; the default scale is 10, so it feels the same
	float amplitude = 1.0f;
	float maxValue = 0.0f;
	for (int i = 0; i < config.octaves; i++)
	{
		total += noise(x * frequency) * amplitude;
		maxValue += amplitude;
		amplitude *= config.persistence;
		frequency *= config.lacunarity;
	}
	return total == 0.0f ? 0.0f : total / maxValue;
}
