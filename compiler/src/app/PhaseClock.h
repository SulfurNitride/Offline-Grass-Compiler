#pragma once

#include <chrono>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Timing for the log (phase-times event). It changes nothing written.
namespace ogc
{
    inline double SecondsSince(std::chrono::steady_clock::time_point start)
    {
        return std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
    }

    // Times one item of a step (a plugin, a cell, a file) into its slot.
    struct ItemTimer
    {
        float& seconds;
        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
        ~ItemTimer() { seconds = static_cast<float>(SecondsSince(start)); }
    };

    // Keeps the slowest of a sequential loop's items.
    struct SlowestTimer
    {
        double& slowestSeconds;
        std::size_t& slowestPosition;
        std::size_t position;
        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
        ~SlowestTimer()
        {
            const auto seconds = SecondsSince(start);
            if (seconds > slowestSeconds) {
                slowestSeconds = seconds;
                slowestPosition = position;
            }
        }
    };

    struct PhaseDetail
    {
        std::size_t items{};
        double slowestSeconds{ -1.0 };
        std::string slowest;
        std::vector<std::pair<std::string, double>> parts;
    };

    // Wall time per phase, in order. Each Mark closes the running phase and
    // starts the next.
    struct PhaseClock
    {
        std::chrono::steady_clock::time_point last{ std::chrono::steady_clock::now() };
        std::string current{ "startup" };
        std::vector<std::pair<std::string, double>> done;
        // Per step: how many items it handled and the slowest one. Only
        // for the log; it changes nothing written.
        std::map<std::string, PhaseDetail> details;

        // seconds[i] < 0: item i was not timed (skipped).
        template <typename Describe>
        void Items(const std::string& phase, const std::vector<float>& seconds,
            Describe&& describe)
        {
            auto& detail = details[phase];
            std::size_t best = seconds.size();
            for (std::size_t i = 0; i < seconds.size(); ++i) {
                if (seconds[i] < 0.0F) {
                    continue;
                }
                ++detail.items;
                if (best == seconds.size() || seconds[i] > seconds[best]) {
                    best = i;
                }
            }
            if (best != seconds.size() && seconds[best] > detail.slowestSeconds) {
                detail.slowestSeconds = seconds[best];
                detail.slowest = describe(best);
            }
        }

        void Part(const std::string& phase, std::string name, double seconds)
        {
            details[phase].parts.emplace_back(std::move(name), seconds);
        }

        void Mark(std::string next)
        {
            const auto now = std::chrono::steady_clock::now();
            done.emplace_back(std::move(current),
                std::chrono::duration<double>(now - last).count());
            current = std::move(next);
            last = now;
        }
    };
}
