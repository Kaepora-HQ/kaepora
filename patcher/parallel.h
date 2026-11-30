#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <future>
#include <thread>
#include <vector>

// Calls each(i) for every i below count, on as many threads as the machine has processors, and no more threads than
// calls. Once every call has returned, throws the error of the lowest i that threw.
inline void ForEachInParallel(size_t count, const auto& each) {
    std::vector<std::exception_ptr> errors(count);
    std::atomic<size_t> next = 0;
    const auto work = [&] {
        for (size_t i = next++; i < count; i = next++) {
            try {
                each(i);
            } catch (...) { errors[i] = std::current_exception(); }
        }
    };
    std::vector<std::future<void>> threads;
    for (size_t n = std::min<size_t>(std::max(std::thread::hardware_concurrency(), 1u), count); n > 0; --n) {
        threads.push_back(std::async(std::launch::async, work));
    }
    for (std::future<void>& thread : threads) {
        thread.get();
    }
    for (const std::exception_ptr& error : errors) {
        if (error) {
            std::rethrow_exception(error);
        }
    }
}
