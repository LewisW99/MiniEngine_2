#pragma once

#include "TestHarness.h"
#include <exception>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class MiniTestSuite
{
public:
    using Test = std::function<void()>;

    void Add(std::string name, Test test)
    {
        m_Tests.push_back({ std::move(name), std::move(test) });
    }

    bool Run() const
    {
        bool passed = true;
        for (const auto& test : m_Tests)
        {
            try
            {
                test.run();
                passed = Expect(true, test.name) && passed;
            }
            catch (const std::exception& error)
            {
                passed = Expect(false, test.name + ": " + error.what()) && passed;
            }
            catch (...)
            {
                passed = Expect(false, test.name + ": unknown exception") && passed;
            }
        }
        return passed;
    }

private:
    struct Entry { std::string name; Test run; };
    std::vector<Entry> m_Tests;
};

inline void MiniRequire(const bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
