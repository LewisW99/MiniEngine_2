#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace MiniEngine::PathEncoding
{
    inline std::string ToUtf8(const std::filesystem::path& path)
    {
        const std::u8string encoded = path.generic_u8string();
        std::string bytes;
        bytes.reserve(encoded.size());
        for (const char8_t value : encoded)
            bytes.push_back(static_cast<char>(value));
        return bytes;
    }

    inline std::filesystem::path FromUtf8(const std::string_view bytes)
    {
        std::u8string encoded;
        encoded.reserve(bytes.size());
        for (const unsigned char value : bytes)
            encoded.push_back(static_cast<char8_t>(value));
        return std::filesystem::path(encoded);
    }
}
