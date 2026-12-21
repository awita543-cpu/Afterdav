#include "../src/assist/timing.hpp"
#include <cstdio>
using namespace afterdav::timing;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d: %s\n", __LINE__, #condition); ++failures; } } while (0)

int main() {
    { Pick pick = pickTick({ 3.3, 3.5 }); CHECK(!pick.exact); CHECK(pick.tick == 3); }
    { Pick pick = pickTick({ 3.9, 4.1 }); CHECK(pick.exact); CHECK(pick.tick == 4); }
    { Pick pick = pickTick({ 2.0, 8.0 }); CHECK(pick.exact); CHECK(pick.tick == 5); }
    { Pick pick = pickTick({ 3.0, 4.0 }, 3); CHECK(pick.exact); CHECK(pick.tick == 3); }
    { Pick pick = pickTick({ 3.0, 3.0 }, 3); CHECK(pick.exact); CHECK(pick.tick == 3); }
    { Pick pick = pickTick({ 3.0, 5.0 }, 3); CHECK(pick.tick == 4); }
    { Pick pick = pickTick({ 0.0, 8.0 }, 6); CHECK(pick.tick >= 6); }
    { Pick pick = pickTick({ 5.0, 4.0 }, 2); CHECK(!pick.exact); CHECK(pick.tick == 2); }
    CHECK(teleported(100, 50, 900, 50, 48));
    CHECK(teleported(100, 50, 100, 200, 48));
    CHECK(!teleported(100, 50, 110, 52, 48));
    {
        DupGuard guard;
        CHECK(guard.accept(1, 10, 5));
        CHECK(!guard.accept(1, 12, 5));
        CHECK(guard.accept(2, 12, 5));
        CHECK(guard.accept(1, 20, 5));
        CHECK(guard.accept(1, 0, 5));
    }
    {
        TickEstimator estimator;
        float length = 0.f;
        float const base = 0.25f;
        for (int index = 0; index < 20; ++index) {
            length = trackTick(estimator, length, base).length;
        }
        CHECK(std::fabs(length - base) < 0.01f);
        float const jitter[] = { 0.23f, 0.27f, 0.24f, 0.26f, 0.25f, 0.28f, 0.22f, 0.25f };
        for (float value : jitter) {
            length = trackTick(estimator, length, value).length;
        }
        CHECK(std::fabs(length - base) < 0.02f);
        bool adopted = false;
        for (int index = 0; index < 12; ++index) {
            auto update = trackTick(estimator, length, 0.1667f);
            length = update.length;
            adopted = adopted || update.changed;
        }
        CHECK(adopted);
        CHECK(std::fabs(length - 0.1667f) < 0.01f);
    }
    {
        TickEstimator estimator;
        float length = trackTick(estimator, 0.f, 0.25f).length;
        for (int index = 0; index < 6; ++index) {
            length = trackTick(estimator, length, 0.25f).length;
        }
        auto spike = trackTick(estimator, length, 1.5f);
        CHECK(!spike.changed);
        CHECK(std::fabs(spike.length - 0.25f) < 0.01f);
    }
    CHECK(wholeStep(0.25f, 0.25f));
    CHECK(wholeStep(0.17f, 0.25f));
    CHECK(!wholeStep(0.10f, 0.25f));
    CHECK(wholeStep(0.01f, 0.f));
    CHECK(stepFraction(0.65, 1.3) > 0.49 && stepFraction(0.65, 1.3) < 0.51);
    CHECK(stepFraction(900.0, 1.3) == 0.0);
    CHECK(stepFraction(-40.0, 1.3) == 0.0);
    CHECK(stepFraction(1.3, 1.3) > 0.99);
    CHECK(stepFraction(5.0, 0.0) == 0.0);
    {
        Motion motion;
        CHECK(!motion.jumped(30.0, 0.0, 0.0, 1.3));
        CHECK(motion.jumped(60.0, 0.0, 0.0, 1.3));
        for (int index = 0; index < 10; ++index) {
            motion.learn(1.3, 0.4);
        }
        CHECK(motion.primed());
        CHECK(!motion.jumped(1.4, 1.0, 2.8, 1.3));
        CHECK(motion.jumped(1.3, 30.0, 2.8, 1.3));
        CHECK(motion.jumped(25.0, 0.0, 0.0, 1.3));
        CHECK(!motion.jumped(10.0, 0.0, 0.0, 1.3));
        motion.reset();
        CHECK(!motion.primed());
    }
    {
        TickClock clock;
        double const length = 1.0 / 240.0;
        clock.advance(length, length);
        CHECK(clock.startsTick && clock.endsTick);
        CHECK(clock.fraction(length) == 0.0);
        clock.advance(length * 0.3, length);
        CHECK(clock.startsTick && !clock.endsTick);
        CHECK(clock.fraction(length) > 0.299 && clock.fraction(length) < 0.301);
        clock.advance(length * 0.7, length);
        CHECK(!clock.startsTick && clock.endsTick);
        CHECK(clock.total > length * 0.99);
    }
    {
        TickClock clock;
        double const length = 1.0 / 240.0;
        clock.advance(length * 0.7, length);
        CHECK(clock.startsTick && !clock.endsTick);
        clock.advance(length * 0.3, length);
        CHECK(!clock.startsTick && clock.endsTick);
        clock.advance(length * 0.1, length);
        clock.advance(length * 0.2, length);
        clock.advance(length * 0.7, length);
        CHECK(clock.endsTick && !clock.startsTick);
    }
    {
        TickClock clock;
        double const length = 1.0 / 240.0;
        clock.advance(length * 0.67, length);
        CHECK(clock.startsTick && !clock.endsTick);
        clock.advance(length * 0.67, length);
        CHECK(clock.startsTick && clock.abandoned > length * 0.66 && clock.abandoned < length * 0.68);
    }
    CHECK(quantizeFraction(0.0) == 0.0);
    CHECK(quantizeFraction(0.5004, 1.0 / 1024.0) > 0.4995 && quantizeFraction(0.5004, 1.0 / 1024.0) < 0.5005);
    CHECK(quantizeFraction(1.7) <= 0.999);
    {
        int probes = 0;
        double const edge = bisectEdge(3.0, 4.0, 1.0 / 128.0, 7, [](double value) { return value >= 3.4; }, &probes);
        CHECK(edge >= 3.4 && edge - 3.4 < 1.0 / 128.0 + 1e-9);
        CHECK(probes <= 7);
        double const right = bisectEdge(5.0, 4.0, 1.0 / 128.0, 7, [](double value) { return value <= 4.62; }, &probes);
        CHECK(right <= 4.62 && 4.62 - right < 1.0 / 128.0 + 1e-9);
        CHECK(windowCenter(edge, right) > 4.0 && windowCenter(edge, right) < 4.1);
    }
    {
        CHECK(foldTickCost(0.0, 0.8, 100) > 0.0079 && foldTickCost(0.0, 0.8, 100) < 0.0081);
        CHECK(foldTickCost(0.01, 5.0, 4) == 0.01);
        double const folded = foldTickCost(0.01, 2.0, 100);
        CHECK(folded > 0.01 && folded < 0.02);
        CHECK(workFloorMs(0.0, 300, 6.0, 36.0) == 0.0);
        CHECK(workFloorMs(0.01, 100, 6.0, 36.0) > 5.99 && workFloorMs(0.01, 100, 6.0, 36.0) < 6.01);
        CHECK(workFloorMs(1.0, 300, 6.0, 36.0) == 36.0);
        CHECK(workFloorMs(0.01, 0, 6.0, 36.0) == 0.0);
    }
    std::printf(failures ? "tests FAILED: %d\n" : "all timing tests passed\n", failures);
    return failures ? 1 : 0;
}
