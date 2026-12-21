#pragma once
#include <chrono>
#include <deque>
#include <mutex>

// Общий лимит для локального приложения. Логины и пароли не сохраняются.
class AuthLimit {
    using Clock = std::chrono::steady_clock;
    std::mutex guard;
    std::deque<Clock::time_point> recent;

  public:
    bool allow(Clock::time_point now = Clock::now()) {
        std::lock_guard<std::mutex> lock(guard);
        while (!recent.empty() && now - recent.front() >= std::chrono::minutes(1))
            recent.pop_front();
        if (recent.size() >= 20)
            return false;
        recent.push_back(now);
        return true;
    }
};
