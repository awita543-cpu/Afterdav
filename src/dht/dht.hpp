#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dvdht {

constexpr int HISTORY = 512;
constexpr int HORIZON_MAX = 380;
constexpr int GAP_MAX = 16;
constexpr int IDLE_INTERVAL_MAX = 8;
constexpr int STALE_TICKS = 480;
constexpr int SLOPE_SPAN = 4;
constexpr int PERIOD_MIN = 6;
constexpr int VERIFY_MAX = 24;
constexpr int CURVE_HORIZON = 24;
constexpr int HOLD_HORIZON = 32;
constexpr int DOUBT_HORIZON = 12;
constexpr float MOVE_EPS = 0.02f;
constexpr float ACCEL_EPS = 0.004f;
constexpr float TOLERANCE = 1.5f;
constexpr float SAFE_ERROR = 3.f;
constexpr float JUMP_DISTANCE = 45.f;

enum class Motion : std::uint8_t { Unknown, Static, Linear, Curved, Oscillating, Erratic };

struct Prediction {
    float x = 0.f;
    float y = 0.f;
    float error = 0.f;
    bool reliable = false;
};

struct Window {
    float behind = 240.f;
    float ahead = 900.f;
    bool contains(float objectX, float playerX, float reach = 0.f) const {
        return objectX + reach >= playerX - behind && objectX - reach <= playerX + ahead;
    }
};

struct Axis {
    std::array<float, HISTORY> ring{};
    std::array<std::uint32_t, 2> turnTick{};
    std::array<float, 2> turnValue{};
    std::array<bool, 2> turnSeen{};
    std::array<float, 2> sideSpan{};
    std::array<float, 2> sideDrift{};
    std::array<std::uint32_t, 2> originTick{};
    std::array<float, 2> originValue{};
    std::array<int, 2> cycles{};
    float reference = 0.f;
    float bendReference = 0.f;
    int smooth = 0;
    float anchor = 0.f;
    float velocity = 0.f;
    float accel = 0.f;
    float period = 0.f;
    float drift = 0.f;
    float residual = 0.f;
    std::uint32_t moveTick = 0;
    int direction = 0;
    int verified = 0;
    int steady = 0;
    int still = 0;
    int breaks = 0;
    bool moved = false;
    bool turned = false;

    void reset(float value, std::uint32_t tick, bool keepMoved) {
        bool const was = keepMoved && moved;
        turnSeen = {};
        sideSpan = {};
        sideDrift = {};
        cycles = {};
        reference = 0.f;
        bendReference = 0.f;
        smooth = 0;
        anchor = value;
        velocity = accel = period = drift = residual = 0.f;
        moveTick = tick;
        direction = verified = steady = still = breaks = 0;
        moved = was;
        turned = false;
        ring[tick % HISTORY] = value;
    }

    float at(std::uint32_t tick) const {
        return ring[tick % HISTORY];
    }

    float lerpAt(double tick) const {
        double const base = std::floor(tick);
        auto const index = static_cast<std::uint32_t>(base);
        float const part = static_cast<float>(tick - base);
        float const low = at(index);
        return part > 0.f ? low + (at(index + 1u) - low) * part : low;
    }

    bool replayable(int count) const {
        return period > 0.f && static_cast<int>(std::ceil(period)) < count;
    }

    bool locked(int count) const {
        return replayable(count) && verified >= std::min(VERIFY_MAX, static_cast<int>(period / 4.f) + 1);
    }

    void turn(int side) {
        float const value = anchor;
        std::uint32_t const tick = moveTick;
        if (turnSeen[side]) {
            auto const span = static_cast<float>(tick - turnTick[side]);
            bool const usable = span >= PERIOD_MIN && span < HISTORY - 2;
            if (usable && cycles[side] > 0 && std::fabs(span - sideSpan[side]) <= 2.f
                && std::fabs(value - turnValue[side] - sideDrift[side]) <= TOLERANCE) {
                ++cycles[side];
            }
            else {
                originTick[side] = turnTick[side];
                originValue[side] = turnValue[side];
                cycles[side] = usable ? 1 : 0;
            }
            sideSpan[side] = usable ? static_cast<float>(tick - originTick[side]) / static_cast<float>(cycles[side]) : 0.f;
            sideDrift[side] = usable ? (value - originValue[side]) / static_cast<float>(cycles[side]) : 0.f;
            int const other = 1 - side;
            bool const agreed = sideSpan[side] > 0.f && sideSpan[other] > 0.f
                && std::fabs(sideSpan[side] - sideSpan[other]) <= 2.f
                && std::fabs(sideDrift[side] - sideDrift[other]) <= TOLERANCE;
            if (agreed) {
                float const next = (sideSpan[side] + sideSpan[other]) * 0.5f;
                if (std::fabs(next - period) > 2.f) {
                    verified = 0;
                }
                period = next;
                drift = (sideDrift[side] + sideDrift[other]) * 0.5f;
                if (std::fabs(drift) <= TOLERANCE * 0.5f) {
                    drift = 0.f;
                }
            }
            else {
                period = 0.f;
                verified = 0;
            }
        }
        turnSeen[side] = true;
        turnTick[side] = tick;
        turnValue[side] = value;
    }

    void push(std::uint32_t tick, float value, int count) {
        turned = false;
        float const previous = at(tick - 1u);
        ring[tick % HISTORY] = value;

        if (replayable(count - 1)) {
            float const expected = lerpAt(static_cast<double>(tick) - period) + drift;
            float const miss = std::fabs(value - expected);
            if (miss <= TOLERANCE) {
                verified = std::min(verified + 1, HISTORY);
                residual = std::max(miss, residual * 0.98f);
                if (locked(count)) {
                    breaks = 0;
                }
            }
            else {
                if (verified > 0) {
                    ++breaks;
                }
                verified = 0;
                period = 0.f;
            }
        }

        float const delta = value - anchor;
        if (std::fabs(delta) > MOVE_EPS) {
            int const sign = delta > 0.f ? 1 : -1;
            if (direction != 0 && sign != direction) {
                turned = true;
                turn(direction > 0 ? 0 : 1);
            }
            direction = sign;
            anchor = value;
            moveTick = tick;
            moved = true;
            still = 0;
        }
        else {
            still = std::min(still + 1, HISTORY);
        }

        int const span = std::min(SLOPE_SPAN, count - 1);
        float slope = span > 0 ? (value - at(tick - span)) / static_cast<float>(span) : 0.f;
        float bend = 0.f;
        if (count > SLOPE_SPAN * 2) {
            bend = (value - 2.f * at(tick - SLOPE_SPAN) + at(tick - SLOPE_SPAN * 2)) / (SLOPE_SPAN * SLOPE_SPAN);
        }
        accel = std::fabs(bend) < ACCEL_EPS ? 0.f : bend;
        if (count > SLOPE_SPAN * 2 && std::fabs(bend - bendReference) <= 0.002f + std::fabs(bendReference) * 0.1f) {
            smooth = std::min(smooth + 1, HISTORY);
        }
        else {
            bendReference = bend;
            smooth = 0;
        }
        velocity = slope + accel * static_cast<float>(span) * 0.5f;

        float const step = value - previous;
        if (count > 2 && std::fabs(step - reference) <= 0.02f + std::fabs(reference) * 0.005f) {
            steady = std::min(steady + 1, HISTORY);
        }
        else {
            reference = step;
            steady = 0;
        }
    }

    Motion motion(int count) const {
        if (locked(count)) {
            return Motion::Oscillating;
        }
        if (!moved) {
            return count > 2 ? Motion::Static : Motion::Unknown;
        }
        if (count <= 2) {
            return Motion::Unknown;
        }
        if (breaks >= 2) {
            return Motion::Erratic;
        }
        if (still >= SLOPE_SPAN) {
            return Motion::Static;
        }
        return accel == 0.f ? Motion::Linear : Motion::Curved;
    }

    Prediction predict(std::uint32_t now, int count, int horizon) const {
        Prediction out;
        float const value = at(now);
        out.x = value;
        if (horizon <= 0) {
            out.reliable = true;
            return out;
        }
        if (locked(count)) {
            int const cycles = static_cast<int>(std::ceil(static_cast<float>(horizon) / period));
            double const source = static_cast<double>(now) + horizon - static_cast<double>(cycles) * period;
            if (source >= static_cast<double>(now) - (count - 1)) {
                out.x = lerpAt(source) + drift * static_cast<float>(cycles);
                out.error = residual * static_cast<float>(cycles);
                out.reliable = out.error <= SAFE_ERROR;
                return out;
            }
        }
        if (!moved) {
            out.reliable = count > 2 && horizon <= HORIZON_MAX;
            return out;
        }
        int const cap = breaks > 0 ? DOUBT_HORIZON : HORIZON_MAX;
        if (still >= SLOPE_SPAN) {
            out.error = horizon <= std::min({ still, HOLD_HORIZON, cap }) ? 0.f : JUMP_DISTANCE;
            out.reliable = out.error == 0.f;
            return out;
        }
        float const h = static_cast<float>(horizon);
        if (accel == 0.f) {
            out.x = value + velocity * h;
            bool const trusted = steady >= SLOPE_SPAN && horizon <= std::min(steady, cap);
            out.error = trusted ? 0.f : std::fabs(velocity) * h;
            out.reliable = trusted;
            return out;
        }
        float reach = h;
        if (velocity * accel < 0.f) {
            reach = std::min(h, -velocity / accel);
        }
        out.x = value + velocity * reach + 0.5f * accel * reach * reach;
        out.error = std::fabs(accel) * h * h * 0.25f;
        out.reliable = horizon <= std::min({ smooth, CURVE_HORIZON, cap }) && out.error <= SAFE_ERROR;
        return out;
    }
};

struct Track {
    std::uintptr_t key = 0;
    std::uint32_t tick = 0;
    int count = 0;
    int interval = 1;
    bool used = false;
    Axis x;
    Axis y;

    void start(std::uint32_t at, float px, float py, bool keepMoved) {
        x.reset(px, at, keepMoved);
        y.reset(py, at, keepMoved);
        tick = at;
        count = 1;
        interval = 1;
    }

    Motion motion() const {
        Motion const a = x.motion(count);
        Motion const b = y.motion(count);
        for (Motion m : { Motion::Unknown, Motion::Erratic, Motion::Curved }) {
            if (a == m || b == m) {
                return m;
            }
        }
        if (a == Motion::Static) {
            return b;
        }
        if (b == Motion::Static) {
            return a;
        }
        return a == b ? a : Motion::Curved;
    }

    bool dynamic() const {
        return x.moved || y.moved;
    }
};

class Tracker {
public:
    explicit Tracker(std::size_t capacity = 192) : m_tracks(std::max<std::size_t>(capacity, 1)) {
        std::size_t size = 4;
        while (size < m_tracks.size() * 2) {
            size *= 2;
        }
        m_table.assign(size, -1);
        m_free.reserve(m_tracks.size());
        clear();
    }

    void clear() {
        std::fill(m_table.begin(), m_table.end(), -1);
        m_free.clear();
        for (std::size_t i = m_tracks.size(); i-- > 0;) {
            m_tracks[i].used = false;
            m_free.push_back(static_cast<int>(i));
        }
        m_swept = 0;
        m_hasSwept = false;
    }

    std::size_t size() const {
        return m_tracks.size() - m_free.size();
    }

    Track const* find(std::uintptr_t key) const {
        std::size_t const mask = m_table.size() - 1;
        for (std::size_t slot = hash(key) & mask; m_table[slot] >= 0; slot = (slot + 1) & mask) {
            Track const& track = m_tracks[m_table[slot]];
            if (track.key == key) {
                return &track;
            }
        }
        return nullptr;
    }

    bool due(std::uintptr_t key, std::uint32_t tick) const {
        Track const* track = find(key);
        return !track || tick < track->tick || tick - track->tick >= static_cast<std::uint32_t>(track->interval);
    }

    bool observe(std::uintptr_t key, std::uint32_t tick, float px, float py) {
        if (!std::isfinite(px) || !std::isfinite(py)) {
            return false;
        }
        Track* track = const_cast<Track*>(find(key));
        if (!track) {
            track = insert(key, tick);
            if (!track) {
                return false;
            }
            track->x.moved = track->y.moved = false;
            track->start(tick, px, py, false);
            return true;
        }
        if (tick == track->tick) {
            return true;
        }
        if (tick < track->tick) {
            track->start(tick, px, py, false);
            return true;
        }
        std::uint32_t const gap = tick - track->tick;
        float const lastX = track->x.at(track->tick);
        float const lastY = track->y.at(track->tick);
        float const jumpX = std::fabs(px - lastX - track->x.velocity * gap);
        float const jumpY = std::fabs(py - lastY - track->y.velocity * gap);
        if (gap > GAP_MAX || std::max(jumpX, jumpY) > JUMP_DISTANCE) {
            bool const changed = px != lastX || py != lastY;
            track->start(tick, px, py, true);
            if (changed) {
                track->x.moved = track->x.moved || px != lastX;
                track->y.moved = track->y.moved || py != lastY;
            }
            return true;
        }
        bool turned[2] = { false, false };
        for (std::uint32_t step = 1; step <= gap; ++step) {
            float const part = static_cast<float>(step) / static_cast<float>(gap);
            std::uint32_t const at = track->tick + step;
            track->count = std::min(track->count + 1, HISTORY);
            track->x.push(at, lastX + (px - lastX) * part, track->count);
            track->y.push(at, lastY + (py - lastY) * part, track->count);
            turned[0] = turned[0] || track->x.turned;
            turned[1] = turned[1] || track->y.turned;
        }
        track->x.turned = turned[0];
        track->y.turned = turned[1];
        track->tick = tick;
        bool const idle = !track->dynamic() && track->count > SLOPE_SPAN * 2;
        track->interval = idle ? std::min(track->interval * 2, IDLE_INTERVAL_MAX) : 1;
        return true;
    }

    Motion motion(std::uintptr_t key) const {
        Track const* track = find(key);
        return track ? track->motion() : Motion::Unknown;
    }

    bool dynamic(std::uintptr_t key) const {
        Track const* track = find(key);
        return track && track->dynamic();
    }

    bool turned(std::uintptr_t key) const {
        Track const* track = find(key);
        return track && (track->x.turned || track->y.turned);
    }

    Prediction predictAt(std::uintptr_t key, std::uint32_t tick) const {
        Track const* track = find(key);
        if (!track || tick < track->tick || tick - track->tick > HORIZON_MAX + GAP_MAX) {
            return {};
        }
        int const horizon = static_cast<int>(tick - track->tick);
        Prediction const a = track->x.predict(track->tick, track->count, horizon);
        Prediction const b = track->y.predict(track->tick, track->count, horizon);
        return { a.x, b.x, std::max(a.error, b.error), a.reliable && b.reliable };
    }

private:
    static std::size_t hash(std::uintptr_t key) {
        auto value = static_cast<std::uint64_t>(key);
        value = (value ^ (value >> 29)) * 0x9E3779B97F4A7C15ull;
        return static_cast<std::size_t>(value >> 32);
    }

    void place(int index) {
        std::size_t const mask = m_table.size() - 1;
        std::size_t slot = hash(m_tracks[index].key) & mask;
        while (m_table[slot] >= 0) {
            slot = (slot + 1) & mask;
        }
        m_table[slot] = index;
    }

    void sweep(std::uint32_t tick) {
        if (m_hasSwept && tick >= m_swept && tick - m_swept < 60u) {
            return;
        }
        m_hasSwept = true;
        m_swept = tick;
        std::fill(m_table.begin(), m_table.end(), -1);
        for (std::size_t i = 0; i < m_tracks.size(); ++i) {
            Track& track = m_tracks[i];
            if (!track.used) {
                continue;
            }
            if (tick < track.tick || tick - track.tick > STALE_TICKS) {
                track.used = false;
                m_free.push_back(static_cast<int>(i));
            }
            else {
                place(static_cast<int>(i));
            }
        }
    }

    Track* insert(std::uintptr_t key, std::uint32_t tick) {
        if (m_free.empty()) {
            sweep(tick);
        }
        if (m_free.empty()) {
            return nullptr;
        }
        int const index = m_free.back();
        m_free.pop_back();
        Track& track = m_tracks[index];
        track.key = key;
        track.used = true;
        place(index);
        return &track;
    }

    std::vector<Track> m_tracks;
    std::vector<int> m_table;
    std::vector<int> m_free;
    std::uint32_t m_swept = 0;
    bool m_hasSwept = false;
};

template <class Object>
bool observeObject(Tracker& tracker, Object* object, std::uint32_t tick, float playerX, Window const& window = {}) {
    if (!object || object->m_isDisabled || object->m_isGroupDisabled || object->m_isNoTouch) {
        return false;
    }
    auto const key = reinterpret_cast<std::uintptr_t>(object);
    if (!tracker.due(key, tick)) {
        return true;
    }
    float const x = object->getPositionX();
    if (!window.contains(x, playerX)) {
        return false;
    }
    return tracker.observe(key, tick, x, object->getPositionY());
}

}
