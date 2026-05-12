#pragma once
#include <filesystem>
#include <vector>
#include <string>
#include <windows.h>

struct MacroStep
{
    UINT  msg;
    WPARAM wParam;
    LPARAM lParam;
    float  delaySeconds; // delay before this step fires
};

struct Macro
{
    std::string            name;
    uint32_t               mapId;   // map where this macro applies (0 = any)
    std::vector<MacroStep> steps;
};

extern std::vector<Macro> g_Macros;

void LoadMacros(const std::filesystem::path& filePath);
void SaveMacros(const std::filesystem::path& filePath);
