// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "gesture.hpp"

#include <cmath>

static constexpr float PI = 3.14159265358979f;

static constexpr int BEZIER_BOX_W = 960;
static constexpr int BEZIER_BOX_H = 540;

static constexpr int FITTS_BOX_W = 700;
static constexpr int FITTS_BOX_H = 440;
static constexpr int FITTS_MIN_DIST = 40;
static constexpr point_t FITTS_FALLBACK_TARGET = {80, 40};
static constexpr float FITTS_BALLISTIC_END = 0.55f;
static constexpr float FITTS_CORRECTION_END = 0.75f;
static constexpr float FITTS_DWELL_END = 0.85f;

static constexpr int DRIFT_AMP_MAX = 45;

static constexpr int SCRIBBLE_BOX_W = 300;
static constexpr int SCRIBBLE_BOX_H = 220;
static constexpr int SCRIBBLE_MIN_HOP = 12;
static constexpr int SCRIBBLE_HOP_TRIES = 8;

static constexpr int SCROLL_PROB_PERCENT = 10;

static uint32_t rand_ms(int32_t lo, int32_t hi)
{
    return static_cast<uint32_t>(rand_range(lo, hi));
}

static float rand_freq()
{
    return 0.6f + static_cast<float>(rand_range(0, 99)) / 100.0f;
}

static float rand_phase()
{
    return static_cast<float>(rand_range(0, 627)) / 100.0f;
}

static point_t rand_point(int box_w, int box_h)
{
    return {rand_range(-box_w / 2, box_w / 2), rand_range(-box_h / 2, box_h / 2)};
}

static point_t lerp_point(point_t a, point_t b, float s)
{
    return {
        round_int(lerpf(static_cast<float>(a.x), static_cast<float>(b.x), s)),
        round_int(lerpf(static_cast<float>(a.y), static_cast<float>(b.y), s)),
    };
}

static void bezier_init(gesture_t &g)
{
    for (int i = 1; i < BEZIER_ORDER; i++) {
        const point_t p = rand_point(BEZIER_BOX_W, BEZIER_BOX_H);
        g.bpx[i] = static_cast<float>(p.x);
        g.bpy[i] = static_cast<float>(p.y);
    }
}

static point_t bezier_eval(const gesture_t &g, float t)
{
    float bx[BEZIER_ORDER + 1];
    float by[BEZIER_ORDER + 1];
    for (int i = 0; i <= BEZIER_ORDER; i++) {
        bx[i] = g.bpx[i];
        by[i] = g.bpy[i];
    }
    for (int k = 1; k <= BEZIER_ORDER; k++) {
        for (int i = 0; i <= BEZIER_ORDER - k; i++) {
            bx[i] = lerpf(bx[i], bx[i + 1], t);
            by[i] = lerpf(by[i], by[i + 1], t);
        }
    }
    return {round_int(bx[0]), round_int(by[0])};
}

static void scribble_init(gesture_t &g, int n)
{
    g.npoints = n;

    point_t prev = {};
    for (int i = 1; i < n - 1; i++) {
        point_t p = {};
        for (int tries = 0; tries < SCRIBBLE_HOP_TRIES; tries++) {
            p = rand_point(SCRIBBLE_BOX_W, SCRIBBLE_BOX_H);
            const int dx = p.x - prev.x;
            const int dy = p.y - prev.y;
            if (dx * dx + dy * dy >= SCRIBBLE_MIN_HOP * SCRIBBLE_MIN_HOP) {
                break;
            }
        }
        g.waypoints[i] = p;
        prev = p;
    }

    float seglen[SCRIBBLE_MAX_POINTS];
    float total = 0.0f;
    for (int i = 0; i < n - 1; i++) {
        const float dx = static_cast<float>(g.waypoints[i + 1].x - g.waypoints[i].x);
        const float dy = static_cast<float>(g.waypoints[i + 1].y - g.waypoints[i].y);
        seglen[i] = std::fmax(std::hypot(dx, dy), 1.0f);
        total += seglen[i];
    }
    float acc = 0.0f;
    for (int i = 0; i < n - 1; i++) {
        acc += seglen[i];
        g.wend[i] = acc / total;
    }
}

static void fitts_init(gesture_t &g)
{
    point_t t = rand_point(FITTS_BOX_W, FITTS_BOX_H);
    if (t.x * t.x + t.y * t.y < FITTS_MIN_DIST * FITTS_MIN_DIST) {
        t = FITTS_FALLBACK_TARGET;
    }
    const float overshoot = 1.06f + static_cast<float>(rand_range(0, 69)) / 1000.0f;
    g.target = t;
    g.overshoot = {round_int(static_cast<float>(t.x) * overshoot), round_int(static_cast<float>(t.y) * overshoot)};
}

static point_t fitts_eval(const gesture_t &g, float t)
{
    constexpr point_t origin = {};
    if (t < FITTS_BALLISTIC_END) {
        return lerp_point(origin, g.overshoot, min_jerk(t / FITTS_BALLISTIC_END));
    }
    if (t < FITTS_CORRECTION_END) {
        const float u = (t - FITTS_BALLISTIC_END) / (FITTS_CORRECTION_END - FITTS_BALLISTIC_END);
        return lerp_point(g.overshoot, g.target, min_jerk(u));
    }
    if (t < FITTS_DWELL_END) {
        return g.target;
    }
    return lerp_point(g.target, origin, min_jerk((t - FITTS_DWELL_END) / (1.0f - FITTS_DWELL_END)));
}

static point_t scribble_eval(const gesture_t &g, float t)
{
    int seg = 0;
    while (seg < g.npoints - 2 && t >= g.wend[seg]) {
        seg++;
    }
    const float t0 = (seg == 0) ? 0.0f : g.wend[seg - 1];
    const float t1 = g.wend[seg];
    const float u = (t1 > t0) ? ((t - t0) / (t1 - t0)) : 1.0f;
    return lerp_point(g.waypoints[seg], g.waypoints[seg + 1], min_jerk(u));
}

static point_t drift_eval(const gesture_t &g, float t)
{
    const float env = std::sin(PI * t);
    const float e = env * env;
    const float a = 2.0f * PI * t;
    return {
        round_int(g.amp_x * e * std::sin(g.freq_x * a + g.phase_x)),
        round_int(g.amp_y * e * std::sin(g.freq_y * a + g.phase_y)),
    };
}

static point_t micro_eval(const gesture_t &g, float t)
{
    const float e = min_jerk((t < 0.5f) ? (t * 2.0f) : (2.0f - t * 2.0f));
    return {round_int(static_cast<float>(g.peak.x) * e), round_int(static_cast<float>(g.peak.y) * e)};
}

motion_mode_t pick_random_mode()
{
    return static_cast<motion_mode_t>(rand_range(static_cast<int32_t>(motion_mode_t::MICRO),
                                                 static_cast<int32_t>(motion_mode_t::BEZIER)));
}

void gesture_start(gesture_t &g, motion_mode_t mode)
{
    g = {};
    g.mode = mode;

    switch (mode) {
    case motion_mode_t::MICRO:
        g.duration_ms = rand_ms(40, 80);
        g.peak = {rand_range(-3, 3), rand_range(-3, 3)};
        if (is_origin(g.peak)) {
            g.peak.x = 1;
        }
        return;

    case motion_mode_t::DRIFT:
        g.duration_ms = rand_ms(900, 2000);
        g.amp_x = static_cast<float>(rand_range(12, DRIFT_AMP_MAX));
        g.amp_y = static_cast<float>(rand_range(8, DRIFT_AMP_MAX - 15));
        g.freq_x = rand_freq();
        g.freq_y = rand_freq();
        g.phase_x = rand_phase();
        g.phase_y = rand_phase();
        break;

    case motion_mode_t::FITTS:
        g.duration_ms = rand_ms(400, 900);
        fitts_init(g);
        break;

    case motion_mode_t::SCRIBBLE:
        g.duration_ms = rand_ms(700, 1600);
        scribble_init(g, rand_range(4, SCRIBBLE_MAX_POINTS));
        break;

    case motion_mode_t::BEZIER:
        g.duration_ms = rand_ms(800, 1400);
        bezier_init(g);
        break;

    case motion_mode_t::RANDOM:
    case motion_mode_t::OFF:
        return;
    }

    if (rand_range(0, 99) < SCROLL_PROB_PERCENT) {
        g.wheel = rand_range(0, 1) ? 1 : -1;
    }
}

point_t gesture_target(const gesture_t &g, float t, bool tremor)
{
    t = clamp01(t);

    point_t p;
    switch (g.mode) {
    case motion_mode_t::MICRO:    return micro_eval(g, t);
    case motion_mode_t::DRIFT:    p = drift_eval(g, t); break;
    case motion_mode_t::FITTS:    p = fitts_eval(g, t); break;
    case motion_mode_t::SCRIBBLE: p = scribble_eval(g, t); break;
    case motion_mode_t::BEZIER:   p = bezier_eval(g, min_jerk(t)); break;
    default:                   return {};
    }

    if (tremor) {
        p.x += rand_range(-1, 1);
        p.y += rand_range(-1, 1);
    }
    return p;
}
