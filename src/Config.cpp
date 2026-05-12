#include "Config.h"
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

Config g_Config;

void LoadConfig(const std::filesystem::path& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;
    json j;
    try { f >> j; } catch (...) { return; }
    g_Config.interactKey        = j.value("interactKey",        (uint16_t)0x46);
    g_Config.proximityWinX      = j.value("proximityWinX",      -1.0f);
    g_Config.proximityWinY      = j.value("proximityWinY",      -1.0f);
    g_Config.proximityWinLocked = j.value("proximityWinLocked",  false);
    g_Config.compassWinX        = j.value("compassWinX",         20.0f);
    g_Config.compassWinY        = j.value("compassWinY",         20.0f);
    g_Config.compassWinLocked   = j.value("compassWinLocked",    false);
}

void SaveConfig(const std::filesystem::path& path)
{
    std::filesystem::create_directories(path.parent_path());
    json j;
    j["interactKey"]        = g_Config.interactKey;
    j["proximityWinX"]      = g_Config.proximityWinX;
    j["proximityWinY"]      = g_Config.proximityWinY;
    j["proximityWinLocked"] = g_Config.proximityWinLocked;
    j["compassWinX"]        = g_Config.compassWinX;
    j["compassWinY"]        = g_Config.compassWinY;
    j["compassWinLocked"]   = g_Config.compassWinLocked;
    std::string content = j.dump(2);

    std::ofstream f(path, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return;
    f << content;
    // Note: f flushes and closes on destructor; on failure the old file
    // is already truncated, but we at least never write partial JSON.
}
