// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "debounce.hpp"
#include "esp_random.h"
#include "gesture.hpp"
#include "hid_report.hpp"
#include "home_path.hpp"
#include "mode.hpp"

static uint32_t s_rng = 1;

uint32_t esp_random(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

static void seed(uint32_t value)
{
    s_rng = value ? value : 1;
}

static int s_checks = 0;
static int s_failures = 0;

#define CHECK(cond)                                                                           \
    do {                                                                                      \
        s_checks++;                                                                           \
        if (!(cond)) {                                                                        \
            s_failures++;                                                                     \
            if (s_failures <= 50) {                                                           \
                std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
            }                                                                                 \
        }                                                                                     \
    } while (0)

static constexpr int TICK_MS = 10;

static const motion_mode_t DRAWABLE[] = {
    motion_mode_t::MICRO, motion_mode_t::DRIFT, motion_mode_t::FITTS, motion_mode_t::SCRIBBLE, motion_mode_t::BEZIER,
};

struct mode_limits_t {
    uint32_t min_ms;
    uint32_t max_ms;
    int max_x;
    int max_y;
};

static mode_limits_t limits_for(motion_mode_t mode)
{
    switch (mode) {
    case motion_mode_t::MICRO:    return {40, 80, 3, 3};
    case motion_mode_t::DRIFT:    return {900, 2000, 46, 31};
    case motion_mode_t::FITTS:    return {400, 900, 396, 250};
    case motion_mode_t::SCRIBBLE: return {700, 1600, 151, 111};
    case motion_mode_t::BEZIER:   return {800, 1400, 481, 271};
    default:                   return {0, 0, 0, 0};
    }
}

static bool same(point_t a, point_t b)
{
    return a.x == b.x && a.y == b.y;
}

static int decode12(unsigned v)
{
    return (v & 0x800) ? static_cast<int>(v) - 0x1000 : static_cast<int>(v);
}

static void decode_report(const uint8_t r[REPORT_LEN], int *dx, int *dy, int *wheel)
{
    *dx = decode12(r[1] | ((r[2] & 0x0Fu) << 8));
    *dy = decode12((r[2] >> 4) | (static_cast<unsigned>(r[3]) << 4));
    *wheel = static_cast<int8_t>(r[4]);
}

static void test_min_jerk()
{
    CHECK(min_jerk(0.0f) == 0.0f);
    CHECK(min_jerk(1.0f) == 1.0f);
    CHECK(min_jerk(-1.0f) == 0.0f);
    CHECK(min_jerk(2.0f) == 1.0f);
    CHECK(std::fabs(min_jerk(0.5f) - 0.5f) < 1e-6f);

    float prev = 0.0f;
    for (int i = 1; i <= 1000; i++) {
        const float v = min_jerk(static_cast<float>(i) / 1000.0f);
        CHECK(v + 1e-6f >= prev);
        prev = v;
    }
}

static void test_mode_next()
{
    static_assert(MODE_COUNT == 7);
    static_assert(mode_next(motion_mode_t::MICRO) == motion_mode_t::DRIFT);
    static_assert(mode_next(motion_mode_t::RANDOM) == motion_mode_t::OFF);
    static_assert(mode_next(motion_mode_t::OFF) == motion_mode_t::MICRO);

    motion_mode_t m = motion_mode_t::MICRO;
    for (int i = 0; i < MODE_COUNT; i++) {
        CHECK(static_cast<int>(m) == i);
        m = mode_next(m);
    }
    CHECK(m == motion_mode_t::MICRO);
}

static void test_pick_random_mode()
{
    seed(7);
    int seen[MODE_COUNT] = {};
    for (int i = 0; i < 10000; i++) {
        const motion_mode_t m = pick_random_mode();
        CHECK(m != motion_mode_t::RANDOM && m != motion_mode_t::OFF);
        seen[static_cast<int>(m)]++;
    }
    for (const motion_mode_t m : DRAWABLE) {
        CHECK(seen[static_cast<int>(m)] > 1500);
    }
}

static void test_gesture_shape()
{
    for (const motion_mode_t mode : DRAWABLE) {
        const mode_limits_t lim = limits_for(mode);
        int scrolls = 0;
        for (uint32_t s = 1; s <= 3000; s++) {
            seed(s);
            gesture_t g;
            gesture_start(g, mode);

            CHECK(g.mode == mode);
            CHECK(g.elapsed_ms == 0);
            CHECK(g.duration_ms >= lim.min_ms && g.duration_ms <= lim.max_ms);
            CHECK(g.wheel >= -1 && g.wheel <= 1);
            scrolls += g.wheel != 0;

            CHECK(same(gesture_target(g, 0.0f, false), {0, 0}));
            CHECK(same(gesture_target(g, 1.0f, false), {0, 0}));

            point_t prev = {};
            for (int i = 1; i <= 1000; i++) {
                const point_t p = gesture_target(g, static_cast<float>(i) / 1000.0f, false);
                CHECK(std::abs(p.x - prev.x) <= 12 && std::abs(p.y - prev.y) <= 12);
                prev = p;
            }

            for (uint32_t ms = 0; ms <= g.duration_ms; ms += TICK_MS) {
                const point_t p = gesture_target(g, static_cast<float>(ms) / static_cast<float>(g.duration_ms), true);
                CHECK(std::abs(p.x) <= lim.max_x);
                CHECK(std::abs(p.y) <= lim.max_y);
            }
        }
        if (mode == motion_mode_t::MICRO) {
            CHECK(scrolls == 0);
        } else {
            CHECK(scrolls > 150 && scrolls < 450);
        }
    }
}

static void test_micro_never_static()
{
    for (uint32_t s = 1; s <= 2000; s++) {
        seed(s);
        gesture_t g;
        gesture_start(g, motion_mode_t::MICRO);
        CHECK(!is_origin(g.peak));
        CHECK(same(gesture_target(g, 0.5f, false), g.peak));
    }
}

static void test_fitts_lands_on_target()
{
    for (uint32_t s = 1; s <= 2000; s++) {
        seed(s);
        gesture_t g;
        gesture_start(g, motion_mode_t::FITTS);
        CHECK(g.target.x * g.target.x + g.target.y * g.target.y >= 40 * 40);
        CHECK(std::abs(g.overshoot.x) >= std::abs(g.target.x) && std::abs(g.overshoot.y) >= std::abs(g.target.y));
        CHECK(same(gesture_target(g, 0.55f, false), g.overshoot));
        CHECK(same(gesture_target(g, 0.75f, false), g.target));
        CHECK(same(gesture_target(g, 0.80f, false), g.target));
    }
}

static void test_scribble_waypoints()
{
    for (uint32_t s = 1; s <= 2000; s++) {
        seed(s);
        gesture_t g;
        gesture_start(g, motion_mode_t::SCRIBBLE);
        CHECK(g.npoints >= 4 && g.npoints <= SCRIBBLE_MAX_POINTS);
        CHECK(is_origin(g.waypoints[0]));
        CHECK(is_origin(g.waypoints[g.npoints - 1]));
        CHECK(g.wend[g.npoints - 2] == 1.0f);
        for (int i = 1; i < g.npoints - 1; i++) {
            CHECK(g.wend[i] > g.wend[i - 1]);
        }
    }
}

static void test_idle_modes_do_nothing()
{
    for (const motion_mode_t mode : {
                motion_mode_t::RANDOM, motion_mode_t::OFF
            }) {
        gesture_t g;
        gesture_start(g, mode);
        CHECK(g.duration_ms == 0);
        CHECK(g.wheel == 0);
        CHECK(same(gesture_target(g, 0.5f, true), {0, 0}));
    }
}

static void test_pack_report_roundtrip()
{
    uint8_t r[REPORT_LEN];
    int dx;
    int dy;
    int wheel;
    for (int x = -AXIS_MAX; x <= AXIS_MAX; x++) {
        const int y = -x / 3 + (x & 7);
        const int w = x % 400;
        pack_report(x, y, w, r);
        decode_report(r, &dx, &dy, &wheel);
        CHECK(r[0] == 0);
        CHECK(dx == x);
        CHECK(dy == clamp_int(y, -AXIS_MAX, AXIS_MAX));
        CHECK(wheel == clamp_int(w, -WHEEL_MAX, WHEEL_MAX));
    }
    for (int y = -AXIS_MAX; y <= AXIS_MAX; y++) {
        pack_report(-y, y, 0, r);
        decode_report(r, &dx, &dy, &wheel);
        CHECK(dx == -y && dy == y && wheel == 0);
    }

    pack_report(5000, -5000, 300, r);
    decode_report(r, &dx, &dy, &wheel);
    CHECK(dx == AXIS_MAX && dy == -AXIS_MAX && wheel == WHEEL_MAX);
    pack_report(-5000, 5000, -300, r);
    decode_report(r, &dx, &dy, &wheel);
    CHECK(dx == -AXIS_MAX && dy == AXIS_MAX && wheel == -WHEEL_MAX);
}

static void test_pack_boot_report()
{
    uint8_t r[BOOT_REPORT_LEN];
    pack_boot_report(-1, 127, r);
    CHECK(r[0] == 0 && r[1] == 0xFF && r[2] == 0x7F);
    pack_boot_report(200, -200, r);
    CHECK(static_cast<int8_t>(r[1]) == BOOT_AXIS_MAX && static_cast<int8_t>(r[2]) == -BOOT_AXIS_MAX);
    pack_boot_report(0, 0, r);
    CHECK(r[0] == 0 && r[1] == 0 && r[2] == 0);
}

struct sent_t {
    int dx;
    int dy;
    int wheel;
};

static void test_drain_delta()
{
    std::vector<sent_t> sent;
    auto ok = [&](int dx, int dy, int w) {
        sent.push_back({dx, dy, w});
        return true;
    };

    point_t pos = {};
    int wheel = 1;
    drain_delta({5000, -300}, pos, wheel, AXIS_MAX, ok);
    CHECK(same(pos, {5000, -300}));
    CHECK(wheel == 0);
    CHECK(sent.size() == 3);
    CHECK(sent[0].dx == 2047 && sent[0].dy == -300 && sent[0].wheel == 1);
    CHECK(sent[1].dx == 2047 && sent[1].dy == 0 && sent[1].wheel == 0);
    CHECK(sent[2].dx == 906 && sent[2].dy == 0 && sent[2].wheel == 0);

    sent.clear();
    pos = {};
    drain_delta({1000, -1000}, pos, wheel, BOOT_AXIS_MAX, ok);
    CHECK(same(pos, {1000, -1000}));
    CHECK(sent.size() == 8);
    for (const sent_t &s : sent) {
        CHECK(std::abs(s.dx) <= BOOT_AXIS_MAX && std::abs(s.dy) <= BOOT_AXIS_MAX);
    }

    sent.clear();
    drain_delta(pos, pos, wheel, AXIS_MAX, ok);
    CHECK(sent.empty());

    wheel = -1;
    drain_delta(pos, pos, wheel, AXIS_MAX, ok);
    CHECK(sent.size() == 1 && sent[0].dx == 0 && sent[0].dy == 0 && sent[0].wheel == -1);
    CHECK(wheel == 0);

    pos = {};
    wheel = 1;
    drain_delta({10, 10}, pos, wheel, AXIS_MAX, [](int, int, int) {
        return false;
    });
    CHECK(same(pos, {0, 0}));
    CHECK(wheel == 1);

    sent.clear();
    pos = {};
    wheel = 1;
    drain_boot_delta({200, -5}, pos, wheel, ok);
    CHECK(same(pos, {200, -5}));
    CHECK(wheel == 0);
    CHECK(sent.size() == 2 && sent[0].wheel == 0 && sent[1].wheel == 0);

    pos = {};
    wheel = 1;
    int calls = 0;
    drain_delta({300, 0}, pos, wheel, BOOT_AXIS_MAX, [&](int, int, int) {
        return ++calls == 1;
    });
    CHECK(same(pos, {BOOT_AXIS_MAX, 0}));
    CHECK(wheel == 0);
}

static void test_motion_is_lossless()
{
    for (const int limit : {
                AXIS_MAX, BOOT_AXIS_MAX
            }) {
        for (const motion_mode_t mode : DRAWABLE) {
            for (uint32_t s = 1; s <= 300; s++) {
                seed(s * 7919);
                gesture_t g;
                gesture_start(g, mode);

                point_t pos = {};
                point_t host = {};
                int wheel = g.wheel;
                int wheel_sum = 0;
                int calls = 0;
                auto flaky = [&](int dx, int dy, int w) {
                    if (++calls % 3 == 0) {
                        return false;
                    }
                    host.x += dx;
                    host.y += dy;
                    wheel_sum += w;
                    return true;
                };

                for (uint32_t ms = 0;; ms += TICK_MS) {
                    const bool final_tick = ms >= g.duration_ms;
                    const float t = final_tick ? 1.0f : static_cast<float>(ms) / static_cast<float>(g.duration_ms);
                    const point_t target = gesture_target(g, t, !final_tick);
                    if (limit == BOOT_AXIS_MAX) {
                        drain_boot_delta(target, pos, wheel, flaky);
                    } else {
                        drain_delta(target, pos, wheel, limit, flaky);
                    }
                    CHECK(same(pos, host));
                    if (final_tick) {
                        break;
                    }
                }

                home_path_t home = {};
                int no_wheel = 0;
                int ticks = 0;
                while (!is_origin(pos) && ticks < 1000) {
                    if (!home.active) {
                        home = home_start(pos);
                    }
                    drain_delta(home_advance(home, TICK_MS), pos, no_wheel, limit, flaky);
                    CHECK(same(pos, host));
                    ticks++;
                }
                CHECK(is_origin(pos));
                CHECK(is_origin(host));
                CHECK(wheel_sum == (limit == BOOT_AXIS_MAX ? 0 : g.wheel));
            }
        }
    }
}

static std::vector<press_t> feed(debounce_t &d, int level, uint32_t &now, uint32_t ticks)
{
    std::vector<press_t> events;
    for (uint32_t i = 0; i < ticks; i++) {
        now++;
        const press_t p = debounce_update(d, level, now);
        if (p != press_t::NONE) {
            events.push_back(p);
        }
    }
    return events;
}

static void test_debounce_from(uint32_t start)
{
    constexpr uint32_t SETTLE = 3;
    constexpr uint32_t LONG = 80;
    uint32_t now = start;
    debounce_t d = debounce_init(1, now, SETTLE, LONG);

    CHECK(feed(d, 0, now, 2).empty());
    CHECK(feed(d, 1, now, 20).empty());

    CHECK(feed(d, 0, now, 20).empty());
    std::vector<press_t> ev = feed(d, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::SHORT);

    CHECK(feed(d, 0, now, 100).empty());
    ev = feed(d, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::LONG);

    CHECK(feed(d, 0, now, LONG - 1).empty());
    ev = feed(d, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::SHORT);

    CHECK(feed(d, 0, now, LONG).empty());
    ev = feed(d, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::LONG);

    CHECK(feed(d, 0, now, 20).empty());
    CHECK(feed(d, 1, now, 1).empty());
    CHECK(feed(d, 0, now, 1).empty());
    ev = feed(d, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::SHORT);
}

static void test_debounce()
{
    test_debounce_from(0);
    test_debounce_from(0xFFFFFFF0u);
    test_debounce_from(0xFFFFFF80u);

    uint32_t now = 0;
    debounce_t held = debounce_init(0, now, 3, 80);
    CHECK(feed(held, 0, now, 200).empty());
    CHECK(feed(held, 1, now, 10).empty());
    CHECK(feed(held, 0, now, 10).empty());
    const std::vector<press_t> ev = feed(held, 1, now, 10);
    CHECK(ev.size() == 1 && ev[0] == press_t::SHORT);
}

static void test_home_path()
{
    CHECK(home_start({2, 2}).duration_ms == 0);
    CHECK(home_start({3, 0}).duration_ms == 0);
    CHECK(home_start({4, 0}).duration_ms == HOME_MIN_MS + 2);
    CHECK(home_start({2000, 2000}).duration_ms == HOME_MAX_MS);

    home_path_t snap = home_start({1, -2});
    CHECK(snap.active);
    CHECK(same(home_advance(snap, TICK_MS), {0, 0}));

    for (int x = -900; x <= 900; x += 37) {
        for (int y = -600; y <= 600; y += 53) {
            home_path_t h = home_start({x, y});
            point_t prev = {x, y};
            const uint32_t max_ticks = (h.duration_ms + TICK_MS - 1) / TICK_MS;
            uint32_t ticks = 0;
            point_t p = prev;
            do {
                p = home_advance(h, TICK_MS);
                CHECK(std::abs(p.x) <= std::abs(prev.x) && std::abs(p.y) <= std::abs(prev.y));
                CHECK(p.x * x >= 0 && p.y * y >= 0);
                prev = p;
                ticks++;
            } while (!is_origin(p) && ticks <= max_ticks);
            CHECK(is_origin(p));
            CHECK(ticks <= (max_ticks > 0 ? max_ticks : 1));
        }
    }
}

int main()
{
    test_min_jerk();
    test_mode_next();
    test_pick_random_mode();
    test_gesture_shape();
    test_micro_never_static();
    test_fitts_lands_on_target();
    test_scribble_waypoints();
    test_idle_modes_do_nothing();
    test_pack_report_roundtrip();
    test_pack_boot_report();
    test_drain_delta();
    test_motion_is_lossless();
    test_debounce();
    test_home_path();

    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
