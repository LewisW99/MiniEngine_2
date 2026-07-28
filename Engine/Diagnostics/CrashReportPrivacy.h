#pragma once

#include "../Core/PathEncoding.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace CrashReportPrivacy
{
    inline void ReplaceAll(std::string& value, const std::string_view needle, const std::string_view replacement)
    {
        if (needle.empty())
        {
            return;
        }

        std::size_t position = 0;
        while ((position = value.find(needle, position)) != std::string::npos)
        {
            value.replace(position, needle.size(), replacement);
            position += replacement.size();
        }
    }

    inline void RedactPathVariants(std::string& value,
        const std::filesystem::path& path,
        const std::string_view replacement)
    {
        if (path.empty())
        {
            return;
        }

        const std::string native = MiniEngine::PathEncoding::ToUtf8(path);
        std::string generic = native;
        std::replace(generic.begin(), generic.end(), '\\', '/');
        ReplaceAll(value, native, replacement);
        if (generic != native)
        {
            ReplaceAll(value, generic, replacement);
        }
    }

    inline std::string RedactText(std::string value,
        const std::filesystem::path& packageRoot,
        const std::filesystem::path& workingDirectory)
    {
        RedactPathVariants(value, packageRoot, "{PackageRoot}");
        RedactPathVariants(value, workingDirectory, "{WorkingDirectory}");
#ifdef _WIN32
        wchar_t* userProfileRaw = nullptr;
        std::size_t userProfileLength = 0;
        if (_wdupenv_s(&userProfileRaw, &userProfileLength, L"USERPROFILE") == 0)
        {
            const std::unique_ptr<wchar_t, decltype(&std::free)> userProfile(userProfileRaw, &std::free);
            if (userProfile != nullptr && userProfileLength > 1)
            {
                RedactPathVariants(value, std::filesystem::path(userProfile.get()), "{UserProfile}");
            }
        }
#else
        if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0')
        {
            RedactPathVariants(value, std::filesystem::path(home), "{UserProfile}");
        }
#endif
        return value;
    }

    inline std::string PackageRelativeDisplayPath(const std::filesystem::path& path,
        const std::filesystem::path& packageRoot)
    {
        std::error_code ec;
        const std::filesystem::path relative = std::filesystem::relative(path, packageRoot, ec);
        const auto first = relative.begin();
        if (!ec && first != relative.end() && *first != "..")
        {
            return MiniEngine::PathEncoding::ToUtf8(relative.generic_string());
        }
        return MiniEngine::PathEncoding::ToUtf8(path.filename());
    }
}
