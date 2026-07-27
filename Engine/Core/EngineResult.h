#pragma once

#include <optional>
#include <string>
#include <utility>

// Recoverable engine failures carry context suitable for diagnostics and editor UI.
enum class EngineErrorCode
{
    InvalidArgument,
    NotFound,
    Io,
    Parse,
    Serialization,
    Asset,
    Cancelled,
    Internal
};

struct EngineError
{
    EngineErrorCode code = EngineErrorCode::Internal;
    std::string message;
    std::string context;
    std::string path;

    [[nodiscard]] static EngineError InvalidArgument(std::string message, std::string context = {})
    {
        return { EngineErrorCode::InvalidArgument, std::move(message), std::move(context), {} };
    }
};

template<typename T>
class Result
{
public:
    static Result Success(T value) { return Result(std::move(value)); }
    static Result Failure(EngineError error) { return Result(std::move(error)); }

    [[nodiscard]] bool Succeeded() const noexcept { return m_Value.has_value(); }
    explicit operator bool() const noexcept { return Succeeded(); }
    [[nodiscard]] T& Value() & { return *m_Value; }
    [[nodiscard]] const T& Value() const& { return *m_Value; }
    [[nodiscard]] EngineError& Error() & { return *m_Error; }
    [[nodiscard]] const EngineError& Error() const& { return *m_Error; }

private:
    explicit Result(T value) : m_Value(std::move(value)) {}
    explicit Result(EngineError error) : m_Error(std::move(error)) {}
    std::optional<T> m_Value;
    std::optional<EngineError> m_Error;
};

template<>
class Result<void>
{
public:
    static Result Success() { return Result(true, {}); }
    static Result Failure(EngineError error) { return Result(false, std::move(error)); }
    [[nodiscard]] bool Succeeded() const noexcept { return m_Succeeded; }
    explicit operator bool() const noexcept { return Succeeded(); }
    [[nodiscard]] const EngineError& Error() const& { return m_Error; }

private:
    Result(bool succeeded, EngineError error) : m_Succeeded(succeeded), m_Error(std::move(error)) {}
    bool m_Succeeded = false;
    EngineError m_Error;
};
