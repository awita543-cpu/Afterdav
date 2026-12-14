#include "../src/path/path.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

double center(double t) {
    double const m = std::fmod(t, 160.0);
    return m < 80.0 ? m : 160.0 - m;
}

bool run(bool ship, double width) {
    double y = 0.0, v = 0.0;
    bool held = false;
    dvpath::Controller ctl;
    ctl.start(false);
    auto move = [&](double& py, double& pv, bool down) {
        if (ship) {
            pv += down ? 0.12 : -0.12;
            pv = std::clamp(pv, -1.6, 1.6);
        }
        else {
            pv = down ? 1.4 : -1.4;
        }
        py += pv;
    };
    for (int t = 0; t < 3000; ++t) {
        int const horizon = 66;
        ctl.advance(1);
        auto eval = [&](std::vector<int> const& at) {
            double py = y, pv = v;
            bool down = held;
            std::size_t next = 0;
            for (int i = 0; i < horizon; ++i) {
                if (next < at.size() && at[next] == i) {
                    down = !down;
                    ++next;
                }
                move(py, pv, down);
                if (std::abs(py - center(t + i + 1)) >= width * 0.5) return i;
            }
            return horizon;
        };
        std::vector<int> route = ctl.plan;
        dvpath::searchPlan(eval, route, horizon, 0, 1, 24);
        ctl.plan = route;
        if (ctl.due()) held = !held;
        move(y, v, held);
        if (std::abs(y - center(t)) >= width * 0.5 + 2.0) {
            std::printf("%s width %.0f dead at %d\n", ship ? "ship" : "wave", width, t);
            return false;
        }
    }
    std::printf("%s width %.0f ok\n", ship ? "ship" : "wave", width);
    return true;
}

int main() {
    bool ok = run(true, 40) & run(true, 28) & run(false, 24) & run(false, 12);
    return ok ? 0 : 1;
}
