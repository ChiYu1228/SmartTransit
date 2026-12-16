#pragma once

#include <cstdint>
#include <limits>

namespace smarttransit {

// 由前端传入经过的秒数。课程演示时可直接跳到指定时刻，无需后台线程。
class SimulationClock {
public:
    static std::int64_t at(int day, int seconds)
    {
        return (static_cast<std::int64_t>(day) - 1) * 86400 + seconds;
    }

    std::int64_t now() const { return now_; }
    void pause() { paused_ = true; }
    void resume() { paused_ = false; }

    bool seek(int day, int seconds)
    {
        if (day < 1 || seconds < 0) return false;
        now_ = at(day, seconds);
        return true;
    }

    bool setSpeed(int factor)
    {
        if (factor < 1) return false;
        speed_ = factor;
        return true;
    }

    bool advance(int seconds)
    {
        if (seconds < 0) return false;
        if (paused_) return true;
        const auto delta = static_cast<std::int64_t>(seconds) * speed_;
        if (delta > (std::numeric_limits<std::int64_t>::max)() - now_) return false;
        now_ += delta;
        return true;
    }

private:
    std::int64_t now_ = 0;
    int speed_ = 1;
    bool paused_ = false;
};

} // namespace smarttransit
