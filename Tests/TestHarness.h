#pragma once

#include <functional>
#include <string>
#include <vector>

struct TestSuite
{
    std::string name;
    std::function<bool()> run;
};

struct TestRunOptions
{
    std::vector<std::string> suiteFilters;
    std::string reportPath;
};

struct TestSuiteResult
{
    std::string name;
    bool passed = false;
    bool skipped = false;
    double durationMilliseconds = 0.0;
    std::string message;
};

struct TestRunSummary
{
    bool passed = true;
    int executed = 0;
    int skipped = 0;
    double durationMilliseconds = 0.0;
    std::vector<TestSuiteResult> suites;
};

bool Expect(bool condition, const std::string& name);
bool RunTestSuites(const std::vector<TestSuite>& suites);
TestRunSummary RunTestSuites(const std::vector<TestSuite>& suites, const TestRunOptions& options);
void ListTestSuites(const std::vector<TestSuite>& suites);
bool WriteTestReport(const std::string& path, const TestRunSummary& summary);
