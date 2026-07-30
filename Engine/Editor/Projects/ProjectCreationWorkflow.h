#pragma once

#include "../../Core/EngineResult.h"

#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace MiniEngine
{
    enum class ProjectCheckSeverity
    {
        Information,
        Warning,
        Error
    };

    struct ProjectCreationCheck
    {
        std::string id;
        std::string label;
        bool passed = false;
        bool blocking = false;
        ProjectCheckSeverity severity = ProjectCheckSeverity::Information;
        std::string detail;
        std::string recovery;
    };

    struct ProjectTemplateDescriptor
    {
        std::string id;
        std::string name;
        std::string description;
        int version = 1;
        std::string focusCommandId;
        std::vector<std::string> capabilities;
    };

    struct ContextHelpEntry
    {
        std::string id;
        std::string title;
        std::string summary;
        std::string commandId;
        std::string documentationPath;
        std::vector<std::string> keywords;
    };

    struct TemplateValidation
    {
        bool valid = false;
        std::vector<std::string> errors;
    };

    class ProjectCreationWorkflow
    {
    public:
        static const std::vector<ProjectTemplateDescriptor>& Templates();
        static const std::vector<ContextHelpEntry>& HelpEntries();

        static std::vector<ProjectCreationCheck> Inspect(
            const std::filesystem::path& parentDirectory,
            bool sdkAvailable,
            bool vcpkgAvailable,
            bool baselineGpuAvailable);
        static bool CanCreate(const std::vector<ProjectCreationCheck>& checks);
        static std::vector<ContextHelpEntry> SearchHelp(
            const std::string& query,
            std::size_t maximumResults = 8);
        static TemplateValidation ValidateTemplate(
            const std::filesystem::path& templateRoot,
            const std::set<std::string>& registeredCommandIds);
        static std::string RecoveryFor(const std::string& failureId);
    };
}
