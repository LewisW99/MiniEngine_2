#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

struct RenderRegressionResult
{
    bool passed = false;
    std::size_t mismatchedPixels = 0;
    double meanAbsoluteError = 0.0;
    std::uint8_t maximumChannelError = 0;
};

struct RenderRegressionPolicy
{
    std::uint8_t channelTolerance = 2;
    double maximumMismatchFraction = 0.001;
    double maximumMeanAbsoluteError = 0.25;
};

inline RenderRegressionResult CompareRenderImages(
    const std::vector<std::uint8_t>& reference,
    const std::vector<std::uint8_t>& candidate,
    const int width,
    const int height,
    const RenderRegressionPolicy& policy)
{
    RenderRegressionResult result;
    if (width <= 0 || height <= 0 ||
        reference.size() != candidate.size() ||
        reference.size() != static_cast<std::size_t>(width * height * 4))
        return result;

    std::uint64_t absoluteError = 0;
    for (std::size_t pixel = 0; pixel < reference.size(); pixel += 4)
    {
        bool mismatched = false;
        for (std::size_t channel = 0; channel < 4; ++channel)
        {
            const auto error = static_cast<std::uint8_t>(std::abs(
                static_cast<int>(reference[pixel + channel]) -
                static_cast<int>(candidate[pixel + channel])));
            absoluteError += error;
            result.maximumChannelError = std::max(result.maximumChannelError, error);
            mismatched = mismatched || error > policy.channelTolerance;
        }
        if (mismatched) ++result.mismatchedPixels;
    }
    result.meanAbsoluteError = static_cast<double>(absoluteError) /
        static_cast<double>(reference.size());
    const double mismatchFraction = static_cast<double>(result.mismatchedPixels) /
        static_cast<double>(width * height);
    result.passed = mismatchFraction <= policy.maximumMismatchFraction &&
        result.meanAbsoluteError <= policy.maximumMeanAbsoluteError;
    return result;
}
