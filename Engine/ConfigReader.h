#pragma once
#include <filesystem>
#include <string>
#include <unordered_map>

std::unordered_map<std::string, std::string> loadConfig(const std::filesystem::path& filename);
std::unordered_map<std::string, std::string> loadConfig(const std::string& filename);
