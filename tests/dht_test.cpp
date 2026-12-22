#include "../src/dht/dht.hpp"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>

static long g_allocations = 0;
void* operator new(std::size_t n) { ++g_allocations; if (void* p = std::malloc(n)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace dvdht;
using Path = std::function<float(std::uint32_t)>;

static void feed(Tracker& t, Path const& fx, Path const& fy, std::uint32_t from, std::uint32_t to) {
    for (std::uint32_t i = from; i <= to; ++i) t.observe(1, i, fx(i), fy(i));
}

static float worst(Tracker const& t, Path const& fx, Path const& fy, std::uint32_t now, int horizon) {
    float error = 0.f;
    for (int h = 1; h <= horizon; ++h) {
        Prediction const p = t.predictAt(1, now + h);
        assert(p.reliable);
        error = std::max({ error, std::fabs(p.x - fx(now + h)), std::fabs(p.y - fy(now + h)) });
    }
    return error;
}

struct Fake {
    bool m_isDisabled = false, m_isGroupDisabled = false, m_isNoTouch = false;
    float x = 100.f, y = 0.f;
    float getPositionX() { return x; }
    float getPositionY() { return y; }
};

int main() {
    Path const still = [](std::uint32_t) { return 90.f; };
    Path const line = [](std::uint32_t t) { return 3000.f - 1.25f * t; };
    Path const sine = [](std::uint32_t t) { return 500.f + 60.f * std::sin(t * 6.2831853f / 120.f); };
    Path const cosine = [](std::uint32_t t) { return 500.f + 60.f * std::cos(t * 6.2831853f / 120.f); };
    Path const triangle = [](std::uint32_t t) { int const m = t % 160; return static_cast<float>(m < 80 ? m : 160 - m); };
    Path const paused = [](std::uint32_t t) { int const m = t % 200; return m < 60 ? float(m) : m < 100 ? 60.f : m < 160 ? float(160 - m) : 0.f; };

    {
        Tracker t; feed(t, still, still, 0, 100);
        assert(t.motion(1) == Motion::Static && !t.dynamic(1));
        assert(worst(t, still, still, 100, HORIZON_MAX) == 0.f);
    }
    {
        Tracker t; feed(t, line, still, 0, 400);
        assert(t.motion(1) == Motion::Linear && t.dynamic(1));
        assert(worst(t, line, still, 400, HORIZON_MAX) < 0.5f);
    }
    for (auto const& [name, path, ticks] : { std::tuple{ "sine", sine, 300u }, std::tuple{ "triangle", triangle, 400u }, std::tuple{ "pingpong", paused, 500u } }) {
        Tracker t; feed(t, path, still, 0, ticks);
        assert(t.motion(1) == Motion::Oscillating);
        float const e = worst(t, path, still, ticks, HORIZON_MAX);
        std::printf("%s worst error over %d ticks: %.3f\n", name, HORIZON_MAX, e);
        assert(e < 2.f);
    }
    {
        Tracker t; feed(t, cosine, sine, 0, 320);
        assert(t.motion(1) == Motion::Oscillating);
        assert(worst(t, cosine, sine, 320, HORIZON_MAX) < 2.f);
    }
    {
        Path const wave = [](std::uint32_t t) { return 500.f + 60.f * std::sin(t * 6.2831853f / 97.3f); };
        Path const slow = [](std::uint32_t t) { return 500.f + 120.f * std::sin(t * 6.2831853f / 333.7f); };
        for (auto const& [name, path, ticks] : { std::tuple{ "sine 97.3", wave, 600u }, std::tuple{ "sine 333.7", slow, 1400u } }) {
            Tracker t; feed(t, path, still, 0, ticks);
            assert(t.motion(1) == Motion::Oscillating);
            float const e = worst(t, path, still, ticks, HORIZON_MAX);
            std::printf("%s worst error over %d ticks: %.3f\n", name, HORIZON_MAX, e);
            assert(e < SAFE_ERROR);
        }
    }
    {
        Path const mixed = [](std::uint32_t t) { return 500.f + 50.f * std::sin(t * 0.06f) + 25.f * std::sin(t * 0.017f); };
        Tracker t; feed(t, mixed, still, 0, 2000);
        assert(t.motion(1) != Motion::Oscillating);
        assert(!t.predictAt(1, 2000 + 200).reliable);
    }
    {
        Path const curve = [](std::uint32_t t) { return 0.01f * t * t; };
        Tracker t; feed(t, curve, still, 0, 60);
        assert(t.motion(1) == Motion::Curved);
        assert(worst(t, curve, still, 60, 12) < 0.5f);
        assert(!t.predictAt(1, 60 + 200).reliable);
    }
    {
        Path const turn = [](std::uint32_t t) { return t <= 100 ? 2.f * t : 200.f - 2.f * (t - 100); };
        Tracker t; feed(t, turn, still, 0, 100);
        assert(!t.turned(1));
        feed(t, turn, still, 101, 101);
        assert(t.turned(1));
        assert(!t.predictAt(1, 101 + 100).reliable);
        feed(t, turn, still, 102, 180);
        assert(t.motion(1) == Motion::Linear);
        assert(worst(t, turn, still, 180, 60) < 0.5f);
    }
    {
        Tracker t; feed(t, sine, still, 0, 300);
        t.observe(1, 301, sine(301) + 20.f, 90.f);
        t.observe(1, 302, sine(302) + 40.f, 90.f);
        assert(t.motion(1) != Motion::Oscillating);
        assert(!t.predictAt(1, 302 + 200).reliable);
    }
    {
        Tracker t; feed(t, line, still, 0, 100);
        t.observe(1, 101, 9000.f, 90.f);
        assert(t.dynamic(1) && !t.predictAt(1, 150).reliable);
    }
    {
        Tracker t; feed(t, still, still, 0, 100);
        std::uint32_t tick = 100; int reads = 0;
        for (int i = 0; i < 80; ++i) if (t.due(1, ++tick)) { t.observe(1, tick, 90.f, 90.f); ++reads; }
        assert(reads <= 14);
        while (!t.due(1, ++tick)) {}
        t.observe(1, tick, 92.f, 90.f);
        assert(t.dynamic(1) && t.due(1, tick + 1));
    }
    {
        Tracker t(4);
        for (std::uintptr_t k = 1; k <= 4; ++k) assert(t.observe(k, 0, 0.f, 0.f));
        assert(!t.observe(5, 1, 0.f, 0.f));
        assert(t.observe(5, 1000, 0.f, 0.f) && t.size() == 1);
        t.clear(); assert(t.size() == 0 && !t.find(5));
        Fake object; assert(observeObject(t, &object, 0, 0.f));
        object.x = 5000.f; Fake far = object; assert(!observeObject(t, &far, 0, 0.f));
        object.m_isGroupDisabled = true; assert(!observeObject(t, &object, 1, 0.f));
    }
    {
        Tracker t(192);
        long const before = g_allocations;
        auto const start = std::chrono::steady_clock::now();
        for (std::uint32_t tick = 0; tick < 2000; ++tick)
            for (std::uintptr_t k = 1; k <= 192; ++k)
                t.observe(k, tick, 500.f + 60.f * std::sin((tick + k) * 0.05f), float(k));
        double const ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
        assert(g_allocations == before);
        std::printf("observe: %.1f ns per object per tick, 0 allocations, %zu KB pool\n", ns / (2000.0 * 192), 192 * sizeof(Track) / 1024);
    }
    std::puts("dht_test: ok");
}
