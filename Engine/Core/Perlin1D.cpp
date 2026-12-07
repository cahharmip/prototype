#include "Perlin1D.h"

float Perlin1D::octaveNoise(float x, const PerlinConfig& config) const
{
	float total = 0.0f;
	float frequency = config.scale;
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
