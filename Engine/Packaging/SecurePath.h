#pragma once

#include "../Core/EngineResult.h"
#include "../Core/PathEncoding.h"
#include <filesystem>
#include <string>

namespace SecurePath
{
    inline Result<std::filesystem::path> ResolveContained(
        const std::filesystem::path& root,
        const std::filesystem::path& relative,
        const bool requireExisting = false)
    {
        if (root.empty() || relative.empty() || relative.is_absolute() ||
            relative.native().size() > 4096 || relative.native().find(typename std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos)
            return Result<std::filesystem::path>::Failure({ EngineErrorCode::InvalidArgument,
                "Package path must be a bounded relative path", MiniEngine::PathEncoding::ToUtf8(relative), MiniEngine::PathEncoding::ToUtf8(root) });

        for (const auto& part : relative)
            if (part == "..")
                return Result<std::filesystem::path>::Failure({ EngineErrorCode::InvalidArgument,
                    "Package path traversal is not allowed", MiniEngine::PathEncoding::ToUtf8(relative), MiniEngine::PathEncoding::ToUtf8(root) });

        std::error_code ec;
        const std::filesystem::path canonicalRoot = std::filesystem::weakly_canonical(root, ec);
        if (ec)
            return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io,
                "Failed to canonicalise package root", ec.message(), MiniEngine::PathEncoding::ToUtf8(root) });
        const std::filesystem::path candidate = std::filesystem::weakly_canonical(canonicalRoot / relative, ec);
        if (ec)
            return Result<std::filesystem::path>::Failure({ EngineErrorCode::Io,
                "Failed to canonicalise package path", ec.message(), MiniEngine::PathEncoding::ToUtf8(relative) });
        const std::filesystem::path confined = candidate.lexically_relative(canonicalRoot);
        const auto first = confined.begin();
        if (confined.empty() || confined.is_absolute() ||
            (first != confined.end() && *first == ".."))
            return Result<std::filesystem::path>::Failure({ EngineErrorCode::InvalidArgument,
                "Package path escapes its root", MiniEngine::PathEncoding::ToUtf8(relative), MiniEngine::PathEncoding::ToUtf8(canonicalRoot) });
        if (requireExisting && !std::filesystem::exists(candidate, ec))
            return Result<std::filesystem::path>::Failure({ EngineErrorCode::NotFound,
                "Required package path does not exist", MiniEngine::PathEncoding::ToUtf8(relative), MiniEngine::PathEncoding::ToUtf8(candidate) });
        return Result<std::filesystem::path>::Success(candidate);
    }
}
