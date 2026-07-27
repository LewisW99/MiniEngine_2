cmake_minimum_required(VERSION 3.25)

# The Visual Studio projects remain the source of truth while the engine is
# transitioning to a native CMake project graph. This meta-build provides one
# manifest-aware, preset-driven command line without duplicating project files.
project(MiniEngineMetaBuild LANGUAGES NONE)

if (NOT WIN32)
    message(FATAL_ERROR "MiniEngine currently supports Windows x64 builds only.")
endif()

set(MINIENGINE_PLATFORM "x64" CACHE STRING "Visual Studio platform")
set(MINIENGINE_WARNINGS_AS_ERRORS OFF CACHE BOOL "Treat first-party warnings as errors")
set(MINIENGINE_ENABLE_STATIC_ANALYSIS OFF CACHE BOOL "Enable MSVC code analysis")
set(MINIENGINE_ENABLE_ASAN OFF CACHE BOOL "Enable the clang-cl AddressSanitizer configuration")

if (DEFINED CMAKE_VS_MSBUILD_COMMAND)
    set(MINIENGINE_MSBUILD "${CMAKE_VS_MSBUILD_COMMAND}")
else()
    find_program(MINIENGINE_MSBUILD NAMES MSBuild.exe msbuild REQUIRED)
endif()

add_custom_target(MiniEngine ALL
    COMMAND "${MINIENGINE_MSBUILD}" "${CMAKE_SOURCE_DIR}/MiniEngine.sln"
        /m:1
        /nodeReuse:false
        /v:minimal
        "/p:Configuration=$<CONFIG>"
        "/p:Platform=${MINIENGINE_PLATFORM}"
        "/p:MiniEngineWarningsAsErrors=$<IF:$<BOOL:${MINIENGINE_WARNINGS_AS_ERRORS}>,true,false>"
        "/p:MiniEngineEnableStaticAnalysis=$<IF:$<BOOL:${MINIENGINE_ENABLE_STATIC_ANALYSIS}>,true,false>"
        "/p:MiniEngineEnableAddressSanitizer=$<IF:$<BOOL:${MINIENGINE_ENABLE_ASAN}>,true,false>"
    USES_TERMINAL
    VERBATIM)
