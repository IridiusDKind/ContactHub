#include "../src/rate_limit.hpp"
#include <iostream>

int main() {
    using namespace std::chrono;
    AuthLimit limit;
    const auto start = steady_clock::now();
    for (int i = 0; i < 20; ++i)
        if (!limit.allow(start)) return 1;
    if (limit.allow(start + seconds(59))) return 2;
    if (!limit.allow(start + seconds(60))) return 3;
    std::cout << "23 AuthLimit OK\n";
}
