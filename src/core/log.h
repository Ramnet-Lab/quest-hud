#pragma once

#include <cstdio>

#define HUD_LOG(level, fmt, ...) std::fprintf(stderr, "[hud %s] " fmt "\n", level, ##__VA_ARGS__)
#define HUD_INFO(fmt, ...) HUD_LOG("info", fmt, ##__VA_ARGS__)
#define HUD_WARN(fmt, ...) HUD_LOG("warn", fmt, ##__VA_ARGS__)
#define HUD_ERROR(fmt, ...) HUD_LOG("error", fmt, ##__VA_ARGS__)
