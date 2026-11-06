#pragma once

namespace TimestepConfig
{
	constexpr int kUpdatePerSecond = 60;
	constexpr double kSecondsPerUpdate = 1.0 / kUpdatePerSecond;
	constexpr long long kMicrosecondsPerUpdate = 1000000 / kUpdatePerSecond;
}