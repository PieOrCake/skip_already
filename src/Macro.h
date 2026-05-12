#pragma once
#include <filesystem>

// ClickEvent and Macro structs defined in Task 2
struct ClickEvent;
struct Macro;

void LoadMacros(const std::filesystem::path& path);
void SaveMacros(const std::filesystem::path& path);
