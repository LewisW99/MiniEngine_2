#pragma once
#include <GL/glew.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

class Shader
{
public:
    GLuint id = 0;
    Shader() = default;
    Shader(const char* vertexSrc, const char* fragmentSrc) { Compile(vertexSrc, fragmentSrc); }
    ~Shader() { Release(); }
    Shader(const Shader&) = delete; Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept { *this = std::move(other); }
    Shader& operator=(Shader&& other) noexcept { if(this!=&other){Release();id=std::exchange(other.id,0);m_LastDiagnostic=std::move(other.m_LastDiagnostic);}return *this; }

    bool Compile(const char* vertexSrc, const char* fragmentSrc);
    bool CompileFiles(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath,
        const std::string& variantDefines = {});
    void Use() const { glUseProgram(id); }
    void Release() noexcept { if(id!=0){glDeleteProgram(id);id=0;} }
    const std::string& LastDiagnostic() const { return m_LastDiagnostic; }
private:
    std::string m_LastDiagnostic;
    static bool CompileStage(GLuint shader, const char* source, const char* label, std::string& diagnostic);
    static std::filesystem::path ResolveSource(const std::filesystem::path& requested);
};
