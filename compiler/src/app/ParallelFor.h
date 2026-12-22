#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <thread>
#include <utility>
#include <vector>

namespace ogc
{
    // Runs body(0..count-1) on up to `threads` workers (0 = one per hardware
    // thread). Each index is independent; callers write only to their own
    // slot. The first exception is rethrown after every worker has stopped.
    template <class Body>
    void ParallelFor(std::size_t count, std::uint32_t threads, Body&& body)
    {
        std::size_t workers = threads != 0 ?
            threads : std::max(1u, std::thread::hardware_concurrency());
        workers = std::min(workers, count);
        if (workers <= 1) {
            for (std::size_t index = 0; index < count; ++index) {
                body(index);
            }
            return;
        }
        std::atomic<std::size_t> next{ 0 };
        std::atomic<bool> stop{ false };
        std::exception_ptr failure;
        std::atomic_flag failureClaimed = ATOMIC_FLAG_INIT;
        {
            std::vector<std::jthread> pool;
            pool.reserve(workers);
            for (std::size_t worker = 0; worker < workers; ++worker) {
                pool.emplace_back([&] {
                    while (!stop.load(std::memory_order_relaxed)) {
                        const auto index =
                            next.fetch_add(1, std::memory_order_relaxed);
                        if (index >= count) {
                            return;
                        }
                        try {
                            body(index);
                        } catch (...) {
                            if (!failureClaimed.test_and_set()) {
                                failure = std::current_exception();
                            }
                            stop.store(true, std::memory_order_relaxed);
                            return;
                        }
                    }
                });
            }
        }
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

}
