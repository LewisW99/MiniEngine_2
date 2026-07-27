#include "pch.h"
#include "Shader.h"
#include <fstream>
#include <sstream>
#ifdef _WIN32
#include <Windows.h>
#endif

bool Shader::CompileStage(const GLuint shader,const char* source,const char* label,std::string& diagnostic)
{
    glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);GLint success=GL_FALSE;glGetShaderiv(shader,GL_COMPILE_STATUS,&success);
    if(success==GL_TRUE)return true;GLint length=0;glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&length);std::string log(static_cast<std::size_t>((std::max)(length,1)),0);glGetShaderInfoLog(shader,length,nullptr,log.data());diagnostic=std::string(label)+": "+log;return false;
}
bool Shader::Compile(const char* vertexSrc,const char* fragmentSrc)
{
    const GLuint vertex=glCreateShader(GL_VERTEX_SHADER),fragment=glCreateShader(GL_FRAGMENT_SHADER);std::string diagnostic;
    const bool stages=CompileStage(vertex,vertexSrc,"VERTEX",diagnostic)&&CompileStage(fragment,fragmentSrc,"FRAGMENT",diagnostic);
    GLuint program=0;bool linked=false;if(stages){program=glCreateProgram();glAttachShader(program,vertex);glAttachShader(program,fragment);glLinkProgram(program);GLint success=GL_FALSE;glGetProgramiv(program,GL_LINK_STATUS,&success);linked=success==GL_TRUE;if(!linked){GLint length=0;glGetProgramiv(program,GL_INFO_LOG_LENGTH,&length);std::string log(static_cast<std::size_t>((std::max)(length,1)),0);glGetProgramInfoLog(program,length,nullptr,log.data());diagnostic="PROGRAM: "+log;}}
    glDeleteShader(vertex);glDeleteShader(fragment);if(!linked){if(program)glDeleteProgram(program);m_LastDiagnostic=diagnostic;std::cerr<<"[Shader] "<<diagnostic<<"\n";return false;}
    const GLuint old=id;id=program;if(old)glDeleteProgram(old);m_LastDiagnostic.clear();return true;
}
std::filesystem::path Shader::ResolveSource(const std::filesystem::path& requested)
{
    if(requested.is_absolute()&&std::filesystem::exists(requested))return requested;
    const std::filesystem::path candidates[]={requested,std::filesystem::path("Shaders")/requested,std::filesystem::path("Engine/Shaders")/requested};
    for(const auto& candidate:candidates)if(std::filesystem::exists(candidate))return candidate;
#ifdef _WIN32
    wchar_t buffer[32768]{};const DWORD size=GetModuleFileNameW(nullptr,buffer,static_cast<DWORD>(std::size(buffer)));if(size>0){const auto beside=std::filesystem::path(buffer).parent_path()/"Shaders"/requested;if(std::filesystem::exists(beside))return beside;}
#endif
    return {};
}
bool Shader::CompileFiles(const std::filesystem::path& vertexPath,const std::filesystem::path& fragmentPath,const std::string& defines)
{
    const auto vertexFile=ResolveSource(vertexPath),fragmentFile=ResolveSource(fragmentPath);if(vertexFile.empty()||fragmentFile.empty()){m_LastDiagnostic="Shader source file not found: "+vertexPath.generic_string()+" / "+fragmentPath.generic_string();return false;}
    auto read=[](const std::filesystem::path& path){std::ifstream file(path);return std::string(std::istreambuf_iterator<char>(file),{});};std::string vertex=read(vertexFile),fragment=read(fragmentFile);
    auto inject=[&](std::string& source){const auto newline=source.find('\n');if(!defines.empty())source.insert(newline==std::string::npos?0:newline+1,defines+"\n");};inject(vertex);inject(fragment);return Compile(vertex.c_str(),fragment.c_str());
}
