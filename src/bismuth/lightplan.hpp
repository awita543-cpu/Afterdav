#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

namespace afterdav::bismuth::light {

inline constexpr float PORTAL_REACH = 300.f;
inline constexpr float PORTAL_RISE = 90.f;
inline constexpr float PICKUP_REACH = 12.f;
inline constexpr std::size_t NO_LEADER = static_cast<std::size_t>(-1);

struct Entry {
    float x = 0.f;
    float y = 0.f;
    int id = 0;
    int family = 0;
    std::uint64_t look = 0;
    float reachX = 0.f;
    float reachY = 0.f;
    bool cullable = false;
};

inline std::vector<std::size_t> plan(std::vector<Entry> const& entries) {
    std::vector<std::size_t> leaders(entries.size(), NO_LEADER);
    std::vector<std::size_t> order(entries.size());
    for (std::size_t index = 0; index < order.size(); ++index) {
        order[index] = index;
    }
    std::sort(order.begin(), order.end(), [&entries](std::size_t left, std::size_t right) {
        auto const& a = entries[left];
        auto const& b = entries[right];
        return std::tie(a.family, a.x, a.y, left) < std::tie(b.family, b.x, b.y, right);
    });
    std::size_t leader = NO_LEADER;
    for (std::size_t const index : order) {
        auto const& entry = entries[index];
        if (leader != NO_LEADER) {
            auto const& first = entries[leader];
            if (entry.cullable && first.family == entry.family && first.id == entry.id && first.look == entry.look
                && std::abs(entry.x - first.x) <= entry.reachX && std::abs(entry.y - first.y) <= entry.reachY) {
                leaders[index] = leader;
                continue;
            }
        }
        leader = entry.cullable ? index : NO_LEADER;
    }
    return leaders;
}

}
