#include "TestHarness.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace
{
    std::string JsonEscape(const std::string& value)
    {
        std::ostringstream escaped;
        for (const char ch : value)
        {
            switch (ch)
            {
            case '\\': escaped << "\\\\"; break;
            case '"': escaped << "\\\""; break;
            case '\n': escaped << "\\n"; break;
            case '\r': escaped << "\\r"; break;
            case '\t': escaped << "\\t"; break;
            default: escaped << ch; break;
            }
        }
        return escaped.str();
    }

    bool ShouldRunSuite(const TestSuite& suite, const TestRunOptions& options)
    {
        if (options.suiteFilters.empty())
        {
            return true;
        }

        return std::find(options.suiteFilters.begin(), options.suiteFilters.end(), suite.name) != options.suiteFilters.end();
    }
}

bool Expect(const bool condition, const std::string& name)
{
    if (condition)
    {
        std::cout << "[PASS] " << name << "\n";
        return true;
    }

    std::cerr << "[FAIL] " << name << "\n";
    return false;
}

bool RunTestSuites(const std::vector<TestSuite>& suites)
{
    return RunTestSuites(suites, TestRunOptions{}).passed;
}

TestRunSummary RunTestSuites(const std::vector<TestSuite>& suites, const TestRunOptions& options)
{
    TestRunSummary summary;
    const auto runStart = std::chrono::high_resolution_clock::now();

    for (const TestSuite& suite : suites)
    {
        if (!ShouldRunSuite(suite, options))
        {
            TestSuiteResult skipped;
            skipped.name = suite.name;
            skipped.skipped = true;
            summary.suites.push_back(skipped);
            ++summary.skipped;
            continue;
        }

        std::cout << "\n[SUITE] " << suite.name << "\n";
        TestSuiteResult result;
        result.name = suite.name;
        const auto suiteStart = std::chrono::high_resolution_clock::now();
        try
        {
            result.passed = suite.run();
        }
        catch (const std::exception& exception)
        {
            result.passed = false;
            result.message = exception.what();
            std::cerr << "[SUITE EXCEPTION] " << suite.name << ": " << exception.what() << "\n";
        }
        catch (...)
        {
            result.passed = false;
            result.message = "Unknown exception";
            std::cerr << "[SUITE EXCEPTION] " << suite.name << ": unknown exception\n";
        }

        const auto suiteEnd = std::chrono::high_resolution_clock::now();
        result.durationMilliseconds = std::chrono::duration<double, std::milli>(suiteEnd - suiteStart).count();
        std::cout << (result.passed ? "[SUITE PASS] " : "[SUITE FAIL] ") << suite.name << "\n";
        std::cout << "[SUITE TIME] " << result.durationMilliseconds << " ms\n";
        summary.passed = result.passed && summary.passed;
        ++summary.executed;
        summary.suites.push_back(result);
    }

    const auto runEnd = std::chrono::high_resolution_clock::now();
    summary.durationMilliseconds = std::chrono::duration<double, std::milli>(runEnd - runStart).count();

    if (!options.reportPath.empty())
    {
        if (WriteTestReport(options.reportPath, summary))
        {
            std::cout << "[REPORT] " << options.reportPath << "\n";
        }
        else
        {
            std::cerr << "[REPORT FAIL] " << options.reportPath << "\n";
            summary.passed = false;
        }
    }

    return summary;
}

void ListTestSuites(const std::vector<TestSuite>& suites)
{
    for (const TestSuite& suite : suites)
    {
        std::cout << suite.name << "\n";
    }
}

bool WriteTestReport(const std::string& path, const TestRunSummary& summary)
{
    std::error_code ec;
    const std::filesystem::path reportPath(path);
    if (!reportPath.parent_path().empty())
    {
        std::filesystem::create_directories(reportPath.parent_path(), ec);
        if (ec)
        {
            return false;
        }
    }

    std::ofstream file(reportPath);
    if (!file.is_open())
    {
        return false;
    }

    file << "{\n";
    file << "  \"format\": \"MiniEngineRegressionReport\",\n";
    file << "  \"version\": 1,\n";
    file << "  \"passed\": " << (summary.passed ? "true" : "false") << ",\n";
    file << "  \"executed\": " << summary.executed << ",\n";
    file << "  \"skipped\": " << summary.skipped << ",\n";
    file << "  \"durationMilliseconds\": " << summary.durationMilliseconds << ",\n";
    file << "  \"suites\": [\n";
    for (std::size_t index = 0; index < summary.suites.size(); ++index)
    {
        const auto& suite = summary.suites[index];
        file << "    {\n";
        file << "      \"name\": \"" << JsonEscape(suite.name) << "\",\n";
        file << "      \"passed\": " << (suite.passed ? "true" : "false") << ",\n";
        file << "      \"skipped\": " << (suite.skipped ? "true" : "false") << ",\n";
        file << "      \"durationMilliseconds\": " << suite.durationMilliseconds << ",\n";
        file << "      \"message\": \"" << JsonEscape(suite.message) << "\"\n";
        file << "    }" << (index + 1 == summary.suites.size() ? "\n" : ",\n");
    }
    file << "  ]\n";
    file << "}\n";
    return true;
}
