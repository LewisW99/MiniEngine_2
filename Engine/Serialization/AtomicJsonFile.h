#pragma once

#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

namespace AtomicJsonFile
{
    inline void Prune(const std::filesystem::path& path, const std::size_t keep)
    {
        std::vector<std::filesystem::directory_entry> backups;
        std::error_code ec;
        const auto directory = path.parent_path().empty() ? std::filesystem::current_path() : path.parent_path();
        for (const auto& entry : std::filesystem::directory_iterator(directory, ec))
            if (entry.path().filename().string().rfind(path.filename().string() + ".recovery.", 0) == 0) backups.push_back(entry);
        std::sort(backups.begin(), backups.end(), [](const auto& a, const auto& b) { return a.last_write_time() > b.last_write_time(); });
        for (std::size_t index = keep; index < backups.size(); ++index) std::filesystem::remove(backups[index], ec);
    }

    inline bool Save(const std::filesystem::path& path, const nlohmann::json& value, const std::size_t recoveryCount = 3)
    {
        std::error_code ec;
        if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), ec);
        const std::filesystem::path temporary = path.string() + ".tmp";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            if (!file.is_open()) return false;
            file << value.dump(4); file.flush();
            if (!file.good()) return false;
        }
        std::ifstream verifyFile(temporary);
        const nlohmann::json verified = nlohmann::json::parse(verifyFile, nullptr, false);
        verifyFile.close();
        if (verified.is_discarded()) { std::filesystem::remove(temporary, ec); return false; }
        if (std::filesystem::exists(path, ec))
        {
            const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
            std::filesystem::copy_file(path, path.string() + ".recovery." + std::to_string(stamp), std::filesystem::copy_options::overwrite_existing, ec);
            Prune(path, recoveryCount);
        }
        ec.clear(); std::filesystem::rename(temporary, path, ec);
        if (ec) { std::filesystem::remove(path, ec); ec.clear(); std::filesystem::rename(temporary, path, ec); }
        return !ec;
    }
}
