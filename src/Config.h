#pragma once
#include <filesystem>
#include <cstdint>

struct Config {
    uint16_t interactKey         = 0x46; // VK_F default
    float    proximityWinX       = -1.0f; // -1 = auto-centre on first show
    float    proximityWinY       = -1.0f;
    bool     proximityWinLocked  = false;
    float    compassWinX         = 20.0f;
    float    compassWinY         = 20.0f;
    bool     compassWinLocked    = false;
};

extern Config g_Config;

void LoadConfig(const std::filesystem::path& path);
void SaveConfig(const std::filesystem::path& path);
