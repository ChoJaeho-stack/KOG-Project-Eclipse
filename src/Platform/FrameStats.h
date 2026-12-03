#pragma once

#include <optional>

struct FrameSample {
    double seconds = 0.0;
    unsigned attempts = 0;
    unsigned submitted = 0;
    unsigned occluded = 0;

    double LoopFps() const noexcept { return attempts / seconds; }
    double SubmitFps() const noexcept { return submitted / seconds; }
    double FrameMilliseconds() const noexcept { return 1000.0 * seconds / attempts; }
};

class FrameStats {
public:
    std::optional<FrameSample> Record(double elapsed, bool submitted, bool occluded) noexcept
    {
        pending_.seconds += elapsed;
        ++pending_.attempts;
        pending_.submitted += submitted;
        pending_.occluded += occluded;
        if (pending_.seconds < 1.0) {
            return std::nullopt;
        }
        const auto result = pending_;
        Reset();
        return result;
    }

    void Reset() noexcept { pending_ = {}; }

private:
    FrameSample pending_{};
};
