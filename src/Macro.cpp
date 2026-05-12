#include "Macro.h"
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::vector<Macro> g_Macros;

void LoadMacros(const std::filesystem::path& path)
{
    g_Macros.clear();
    std::ifstream f(path);
    if (!f.is_open()) return;

    json j;
    try { f >> j; } catch (...) { return; }

    for (auto& item : j) {
        try {
            Macro m;
            m.name            = item.value("name", "");
            m.position.X      = item["position"].value("x", 0.0f);
            m.position.Y      = item["position"].value("y", 0.0f);
            m.position.Z      = item["position"].value("z", 0.0f);
            m.proximityRadius  = item.value("radius",       1.6f);
            m.repeatCount      = item.value("repeat",       1);
            m.initialDelayMs   = item.value("initialDelay", 500);
            m.enabled         = item.value("enabled", true);
            m.mapId           = item.value("mapId",    (uint32_t)0);
            m.interactTrigger = item.value("interact", false);
            for (auto& c : item["clicks"]) {
                ClickEvent e;
                e.relX    = c.value("rx", 0.0f);
                e.relY    = c.value("ry", 0.0f);
                e.delayMs = c.value("ms", 100);
                m.clicks.push_back(e);
            }
            g_Macros.push_back(std::move(m));
        } catch (...) {
            // skip malformed entry
        }
    }
}

void SaveMacros(const std::filesystem::path& path)
{
    std::filesystem::create_directories(path.parent_path());
    json j = json::array();
    for (auto& m : g_Macros) {
        json item;
        item["name"]     = m.name;
        item["position"] = { {"x", m.position.X}, {"y", m.position.Y}, {"z", m.position.Z} };
        item["radius"]        = m.proximityRadius;
        item["repeat"]        = m.repeatCount;
        item["initialDelay"]  = m.initialDelayMs;
        item["enabled"]  = m.enabled;
        item["mapId"]    = m.mapId;
        item["interact"] = m.interactTrigger;
        item["clicks"]   = json::array();
        for (auto& c : m.clicks) {
            item["clicks"].push_back({ {"rx", c.relX}, {"ry", c.relY}, {"ms", c.delayMs} });
        }
        j.push_back(item);
    }
    std::ofstream f(path);
    if (!f.is_open()) return;
    f << j.dump(2);
}
