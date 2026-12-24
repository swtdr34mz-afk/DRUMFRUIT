/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Render.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <cmath>
#include "../../common/SwtdPicture.h"

namespace dfui
{
/* ======================================================================================= speed === */
float bucket(float density)
{
    static constexpr float STEPS[] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
    for (float s : STEPS)
        if (density <= s * 1.001f)
            return s;
    return density;
}

namespace
{
std::atomic<juce::uint32> lastMotion{0};
}
void markMotion() { lastMotion.store(juce::jmax((juce::uint32)1, juce::Time::getMillisecondCounter())); }
bool inMotion()
{
    const auto t = lastMotion.load();
    return t != 0 && juce::Time::getMillisecondCounter() - t < 280u;
}

struct Workers::Pool {
    std::mutex m, callLock;
    std::condition_variable wake, done;
    std::vector<std::thread> threads;
    const std::function<void(int)> *job = nullptr;
    int rows = 0, active = 0;
    std::atomic<int> next{0};
    juce::uint64 gen = 0;
    bool quit = false;

    void run(const std::function<void(int)> &fn, int n)
    {
        for (int y; (y = next.fetch_add(1)) < n;)
            fn(y);
    }
    void loop()
    {
        juce::uint64 seen = 0;
        for (;;) {
            std::unique_lock<std::mutex> l(m);
            wake.wait(l, [&] { return quit || gen != seen; });
            if (quit)
                return;
            seen = gen;
            if (job == nullptr)
                continue;
            auto *fn = job;
            const int n = rows;
            ++active;
            l.unlock();
            run(*fn, n);
            l.lock();
            if (--active == 0)
                done.notify_all();
        }
    }
    void parallel(int n, const std::function<void(int)> &fn)
    {
        std::lock_guard<std::mutex> c(callLock);
        {
            std::lock_guard<std::mutex> l(m);
            job = &fn;
            rows = n;
            next.store(0);
            ++gen;
        }
        wake.notify_all();
        run(fn, n);
        std::unique_lock<std::mutex> l(m);
        done.wait(l, [&] { return active == 0; });
        job = nullptr;   /* (a helper waking late finds nothing to do) */
    }
};

namespace
{
std::atomic<Workers::Pool *> livePool{nullptr};
}

Workers::Workers()
{
    /* (held through a juce::SharedResourcePointer: the first panel opened starts them, any more share them) */
    pool = std::make_unique<Pool>();
    const int n = juce::jlimit(0, 31, (int)std::thread::hardware_concurrency() - 1);
    for (int i = 0; i < n; ++i)
        pool->threads.emplace_back([p = pool.get()] { p->loop(); });
    livePool.store(pool.get());
}
Workers::~Workers()
{
    /* (the last panel closes: all of them stopped and waited for, here and now - never left running
     * until the plugin's library is unloaded, where a host waits on them for ever) */
    livePool.store(nullptr);
    std::lock_guard<std::mutex> c(pool->callLock);
    {
        std::lock_guard<std::mutex> l(pool->m);
        pool->quit = true;
    }
    pool->wake.notify_all();
    for (auto &t : pool->threads)
        t.join();
}

void parallelRows(int rows, const std::function<void(int)> &row)
{
    auto *p = livePool.load();
    if (p == nullptr || p->threads.empty() || rows < 8) {
        for (int i = 0; i < rows; ++i)
            row(i);
        return;
    }
    p->parallel(rows, row);
}

namespace
{
struct V3 {
    float x, y, z;
};
inline V3 norm3(V3 v)
{
    float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 0.0f ? V3{v.x / l, v.y / l, v.z / l} : V3{0, 0, 1};
}
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float smooth(float a, float b, float x)
{
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
const V3 L = norm3({-0.55f, -0.75f, 0.95f});          /* the key light, from the upper left */
const V3 H = norm3({L.x, L.y, L.z + 1.0f});           /* (halfway to the eye, straight above) */
const V3 LAMP = norm3({0.62f, -0.5f, 0.75f});         /* the lamp, upper right */
const V3 HL = norm3({LAMP.x, LAMP.y, LAMP.z + 1.0f});

inline uint32_t hash(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float h01(int x, int y, uint32_t s) { return (float)(hash(x, y, s) & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, uint32_t s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm(float x, float y, uint32_t s, int oct = 4)
{
    float v = 0.0f, a = 0.5f, f = 1.0f;
    for (int i = 0; i < oct; i++) {
        v += a * vnoise(x * f, y * f, s + (uint32_t)i * 101u);
        f *= 2.03f;
        a *= 0.5f;
    }
    return v;
}
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    float next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float)(s & 0xffffff) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};
inline void put(juce::Image::BitmapData &bd, int x, int y, float r, float g, float b, float a)
{
    bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), clamp01(a)));
}
inline float dropShadow(float dx, float dy, float ox, float oy, float spread, float strength)
{
    float sx = dx - ox, sy = dy - oy, sr = std::sqrt(sx * sx + sy * sy);
    float t = clamp01(1.0f - (sr - 0.85f) / spread);
    return strength * t * t;
}
/* the soft shadow of a rounded rectangle (half sizes hw, hh, in its own units), offset */
inline float boxShadow(float px, float py, float hw, float hh, float rad, float ox, float oy, float spread, float strength)
{
    float qx = std::fabs(px - ox) - (hw - rad), qy = std::fabs(py - oy) - (hh - rad);
    float d = std::sqrt(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qy, 0.0f) * std::max(qy, 0.0f)) - rad;
    float t = clamp01(1.0f - d / spread);
    return strength * t * t;
}
/* a rounded rectangle's signed distance (negative inside) */
inline float boxDist(float px, float py, float hw, float hh, float rad)
{
    float qx = std::fabs(px) - (hw - rad), qy = std::fabs(py) - (hh - rad);
    float o = std::sqrt(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qy, 0.0f) * std::max(qy, 0.0f));
    return o + std::min(std::max(qx, qy), 0.0f) - rad;
}
/* a flat-topped hexagon's signed distance (half width hw, half height hh, corners rounded by rad) */
inline float hexDist(float px, float py, float hw, float hh, float rad)
{
    hw -= rad, hh -= rad;
    float ax = std::fabs(px), ay = std::fabs(py);
    float len = std::sqrt(hh * hh + 0.25f * hw * hw);
    float d = std::max(ay - hh, (hh * ax + 0.5f * hw * ay - hh * hw) / len);
    return d - rad;
}
/* a fingerprint's grease at (u, v) in its own frame (-1..1): its ridges in whorls, smeared, faded to its edge */
float printAt(float u, float v, uint32_t seed, float ridges)
{
    float r = std::sqrt(u * u + v * v * 0.75f);
    if (r >= 1.0f)
        return 0.0f;
    float wu = u + 0.35f * (fbm(u * 1.3f + 7.0f, v * 1.3f, seed, 3) - 0.5f);
    float wv = v + 0.35f * (fbm(u * 1.3f, v * 1.3f + 4.0f, seed + 5u, 3) - 0.5f);
    float cu = wu * 1.25f, cv = (wv + 0.35f) * 0.85f;
    float loop = std::sqrt(cu * cu + cv * cv) + 0.22f * cv * std::fabs(cu) - 0.12f * cu;
    float ridge = 0.5f + 0.5f * std::sin(loop * ridges * 6.2832f);
    float press = smooth(0.35f, 0.75f, fbm(u * 2.2f + 1.0f, v * 2.2f, seed + 9u, 3));
    float edge = 1.0f - smooth(0.4f, 1.0f, r);
    float smear = smooth(0.2f, 0.75f, fbm(u * 0.9f + 3.0f, v * 3.5f, seed + 13u, 3));
    return edge * (0.45f * smear + 0.55f * press * ridge) * (0.5f + 0.5f * smear);
}
struct WearGrid {
    int gw = 0, gh = 0;
    float cell = 4.0f;
    std::vector<float> v;
    WearGrid(float w, float h, const std::vector<juce::Point<float>> &hot, float rx, float ry)
    {
        gw = (int)(w / cell) + 2;
        gh = (int)(h / cell) + 2;
        v.assign((size_t)(gw * gh), 0.0f);
        for (auto &p : hot) {
            int x0 = juce::jmax(0, (int)((p.x - rx) / cell)), x1 = juce::jmin(gw - 1, (int)((p.x + rx) / cell) + 1);
            int y0 = juce::jmax(0, (int)((p.y - ry) / cell)), y1 = juce::jmin(gh - 1, (int)((p.y + ry) / cell) + 1);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x * cell - p.x) / rx, dy = ((float)y * cell - p.y) / ry, q = dx * dx + dy * dy;
                    if (q < 1.0f) {
                        float &t = v[(size_t)(y * gw + x)];
                        t = juce::jmax(t, (1.0f - q) * (1.0f - q));
                    }
                }
        }
    }
    float at(float x, float y) const
    {
        float fx = x / cell, fy = y / cell;
        int xi = juce::jlimit(0, gw - 2, (int)fx), yi = juce::jlimit(0, gh - 2, (int)fy);
        float tx = clamp01(fx - (float)xi), ty = clamp01(fy - (float)yi);
        const float *r0 = &v[(size_t)(yi * gw + xi)], *r1 = r0 + gw;
        return (r0[0] * (1 - tx) + r0[1] * tx) * (1 - ty) + (r1[0] * (1 - tx) + r1[1] * tx) * ty;
    }
};
} // namespace

namespace { std::atomic<bool> darkCase{false}; }
void setDarkPanel(bool on) { darkCase.store(on); }
bool darkPanel() { return darkCase.load(); }

float jitter(uint32_t seed, int k) { return h01(k, 77, seed) * 2.0f - 1.0f; }
float shadowMargin(float d) { return d * 0.32f + 4.0f; }

/* ==================================================================================== the face === */
juce::Image renderFace(float w, float h, float sc, const std::vector<juce::Point<float>> &hot)
{
    const int W = juce::jmax(4, (int)std::ceil(w * sc)), Hh = juce::jmax(4, (int)std::ceil(h * sc));
    juce::Image img = swtd::picture(juce::Image::RGB, W, Hh, false);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const WearGrid wg(w, h, hot, 60.0f, 50.0f);
    const float side = 9.0f;      /* the orange sides of the case */
    const float lampX = 0.80f * w, lampY = 0.14f * h;
    const bool dark = darkPanel();
    parallelRows(Hh, [&](int y) {
        const float uy = ((float)y + 0.5f) / sc;
        for (int x = 0; x < W; x++) {
            const float ux = ((float)x + 0.5f) / sc;
            float r, g, b;
            float sd = std::min(ux, w - ux);
            if (sd < side) {
                /* the side panels: orange, rounded over towards the outside; a little of the satin paint's sheen */
                float t = sd / side;
                float a = (1.0f - t) * 1.2f;
                V3 n = norm3({(ux < w * 0.5f ? -1.0f : 1.0f) * std::sin(a), 0.0f, std::cos(a)});
                float diff = 0.35f + 0.65f * juce::jmax(0.0f, dot3(n, L));
                float spec = 0.10f * std::pow(juce::jmax(0.0f, dot3(n, HL)), 30.0f);
                float grit = (h01(x, y, 31u) - 0.5f) * 0.03f;
                r = (0.92f * diff + spec + grit) * (1.0f - 0.12f * uy / h);
                g = (0.41f * diff + spec * 0.9f + grit) * (1.0f - 0.12f * uy / h);
                b = (0.13f * diff + spec * 0.8f + grit) * (1.0f - 0.12f * uy / h);
                if (sd < 1.2f) {
                    r *= 0.5f + 0.4f * sd;
                    g *= 0.5f + 0.4f * sd;
                    b *= 0.5f + 0.4f * sd;
                }
                bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), 1.0f));
                continue;
            }
            /* the paint: a fine orange-peel (its normal from the noise's slope) */
            const float f = 0.8f;
            float n0 = fbm(ux * f, uy * f, 7u, 3);
            float nx = fbm(ux * f + 0.15f, uy * f, 7u, 3) - n0, ny = fbm(ux * f, uy * f + 0.15f, 7u, 3) - n0;
            V3 n = norm3({-nx * 0.9f, -ny * 0.9f, 1.0f});
            /* the top's edge: a rounded lip where it meets the sides and at the top and bottom */
            float ed = std::min(sd - side, std::min(uy, h - uy));
            if (ed < 5.0f) {
                float t = 1.0f - ed / 5.0f;
                float a = t * t * 0.9f;
                float dx = sd - side < std::min(uy, h - uy) ? (ux < w * 0.5f ? -1.0f : 1.0f) : 0.0f;
                float dy = dx == 0.0f ? (uy < h * 0.5f ? -1.0f : 1.0f) : 0.0f;
                n = norm3({n.x + dx * std::sin(a), n.y + dy * std::sin(a), n.z * std::cos(a)});
            }
            float diff = juce::jmax(0.0f, dot3(n, L));
            float light = 1.0f - 0.10f * (ux / w) - 0.14f * (uy / h);
            /* the paint is never quite even: a slow mottle, a touch yellower in places (age) */
            float mottle = fbm(ux * 0.010f, uy * 0.010f, 404u, 3) - 0.5f;
            float age = smooth(0.45f, 0.8f, fbm(ux * 0.004f + 3.0f, uy * 0.004f, 99u, 3));
            float base = dark ? 0.135f + 0.008f * mottle : 0.885f + 0.02f * mottle;
            if (dark) {   /* graphite: a cool dark grey, its orange-peel shows more in the light */
                r = base * 0.97f * (0.72f + 0.42f * diff) * light;
                g = base * (0.72f + 0.42f * diff) * light;
                b = base * 1.06f * (0.72f + 0.42f * diff) * light;
            } else {
                r = base * (0.80f + 0.22f * diff) * light;
                g = base * 0.988f * (0.80f + 0.22f * diff) * light;
                b = base * (0.955f - 0.035f * age) * (0.80f + 0.22f * diff) * light;
            }
            /* the lamp's reflection: a broad soft spot, broken up - only where the paint is smooth enough to show it */
            float lx = (ux - lampX) / (0.30f * w), ly = (uy - lampY) / (0.26f * h);
            float spot = std::exp(-(lx * lx + ly * ly) * 1.6f);
            float smoothPaint = smooth(0.30f, 0.75f, fbm(ux * 0.012f + 11.0f, uy * 0.012f, 515u, 3));
            float glint = std::pow(juce::jmax(0.0f, dot3(n, HL)), 80.0f);
            float sheen = spot * (0.035f + 0.03f * smoothPaint + 0.05f * glint * (0.4f + 0.6f * smoothPaint)) * (dark ? 1.5f : 1.0f);
            r += sheen;
            g += sheen;
            b += sheen * 0.97f;
            /* the grime: a grey film in the corners and along the edges, and where hands go */
            float wear = wg.at(ux, uy);
            float grime = 0.03f * (1.0f - smooth(0.0f, 30.0f, ed)) + wear * (0.012f + 0.02f * fbm(ux * 0.07f, uy * 0.07f, 55u, 3));
            if (dark) {   /* (on graphite the grime is a pale dusty film) */
                r += grime * 0.85f;
                g += grime * 0.82f;
                b += grime * 0.78f;
            } else {
                r -= grime * 0.95f;
                g -= grime;
                b -= grime * 1.1f;
            }
            /* the paint's grit */
            float grit = (h01(x, y, 17u) - 0.5f) * (dark ? 0.010f : 0.016f);
            r += grit;
            g += grit;
            b += grit;
            bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), 1.0f));
        }
    });
    return img;
}

void addFingerprints(juce::Image &img, float sc, const std::vector<juce::Point<float>> &where, uint32_t seed)
{
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    Rng rnd(seed);
    const float W = (float)img.getWidth() / sc, Hh = (float)img.getHeight() / sc;
    for (auto &p : where) {
        float a = rnd.range(-0.9f, 0.9f), sw = rnd.range(14.0f, 19.0f), sh = sw * rnd.range(1.15f, 1.4f);
        float strength = rnd.range(0.5f, 1.0f);
        uint32_t ps = (uint32_t)(rnd.next() * 100000.0f);
        int x0 = juce::jmax(0, (int)((p.x - sh) * sc)), x1 = juce::jmin(img.getWidth() - 1, (int)((p.x + sh) * sc));
        int y0 = juce::jmax(0, (int)((p.y - sh) * sc)), y1 = juce::jmin(img.getHeight() - 1, (int)((p.y + sh) * sc));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float ux = (float)x / sc - p.x, uy = (float)y / sc - p.y;
                float u = (ux * std::cos(a) + uy * std::sin(a)) / (sw * 0.5f), v = (-ux * std::sin(a) + uy * std::cos(a)) / (sh * 0.5f);
                float f = printAt(u, v, ps, sw / 1.0f) * strength;
                if (f <= 0.0f)
                    continue;
                auto c = bd.getPixelColour(x, y);
                /* on matte off-white: a faint grey of the skin's grease, and a sheen where the lamp falls on it */
                float lx = ((float)x / sc - 0.8f * W) / (0.35f * W), ly = ((float)y / sc - 0.14f * Hh) / (0.3f * Hh);
                float lamp = std::exp(-(lx * lx + ly * ly) * 1.3f);
                /* (on graphite: a pale haze of the grease instead, and the lamp shows in it more) */
                float dark = (darkPanel() ? -0.03f : 0.045f) * f, shine = 0.05f * f * lamp * (darkPanel() ? 1.6f : 1.0f);
                float r = c.getFloatRed() - dark + shine, g = c.getFloatGreen() - dark * 1.02f + shine,
                      b = c.getFloatBlue() - dark * 1.1f + shine;
                bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), 1.0f));
            }
    }
}

void drawScratches(juce::Graphics &g, juce::Rectangle<float> area, int n, uint32_t seed, bool onLight)
{
    Rng rnd(seed);
    for (int i = 0; i < n; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        float a = rnd.range(-0.5f, 0.5f) + (rnd.next() < 0.3f ? 1.57f : 0.0f);
        float l = rnd.range(5.0f, 40.0f);
        juce::Path p;
        p.startNewSubPath(x, y);
        float bend = rnd.range(-0.05f, 0.05f);
        for (int k = 1; k <= 6; k++) {
            float t = (float)k / 6.0f, aa = a + bend * t * 6.0f;
            p.lineTo(x + std::cos(aa) * l * t, y + std::sin(aa) * l * t);
        }
        if (onLight) {
            /* on the paint: a grey groove, dirt in it, its lit lip */
            g.setColour(juce::Colour::fromFloatRGBA(0.35f, 0.34f, 0.32f, rnd.range(0.06f, 0.16f)));
            g.strokePath(p, juce::PathStrokeType(rnd.range(0.3f, 0.6f)));
            g.setColour(juce::Colours::white.withAlpha(0.18f));
            g.strokePath(p, juce::PathStrokeType(0.25f), juce::AffineTransform::translation(-0.35f, -0.35f));
        } else {
            g.setColour(juce::Colours::white.withAlpha(rnd.range(0.025f, 0.09f)));
            g.strokePath(p, juce::PathStrokeType(rnd.range(0.35f, 0.8f)));
        }
    }
}

void drawDust(juce::Graphics &g, juce::Rectangle<float> area, int n, uint32_t seed, float sc)
{
    Rng rnd(seed);
    const float px = 1.0f / sc;
    for (int i = 0; i < n; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        float s = juce::jmax(px * 0.6f, rnd.range(0.2f, 0.8f) * (rnd.next() < 0.1f ? 1.8f : 1.0f));
        float a = rnd.range(0.3f, 0.85f);
        /* dust on a light panel: grey specks (and a few darker grains), each its tiny shadow */
        g.setColour(juce::Colours::black.withAlpha(0.12f * a));
        g.fillEllipse(x - s + s * 0.5f, y - s + s * 0.7f, 2 * s, 2 * s);
        float tone = rnd.next() < 0.2f ? rnd.range(0.2f, 0.35f) : rnd.range(0.48f, 0.62f);
        g.setColour(juce::Colour::fromFloatRGBA(tone, tone * 0.97f, tone * 0.93f, a));
        g.fillEllipse(x - s, y - s, 2 * s, 2 * s);
    }
    for (int i = 0; i < n / 50 + 1; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        juce::Path p;
        p.startNewSubPath(x, y);
        float a = rnd.range(0.0f, 6.28f), l = rnd.range(3.0f, 10.0f);
        p.cubicTo(x + std::cos(a) * l * 0.4f + rnd.range(-2.0f, 2.0f), y + std::sin(a) * l * 0.4f + rnd.range(-2.0f, 2.0f),
                  x + std::cos(a) * l * 0.7f + rnd.range(-2.0f, 2.0f), y + std::sin(a) * l * 0.7f + rnd.range(-2.0f, 2.0f),
                  x + std::cos(a) * l, y + std::sin(a) * l);
        g.setColour(juce::Colour::fromFloatRGBA(0.4f, 0.39f, 0.37f, rnd.range(0.15f, 0.3f)));
        g.strokePath(p, juce::PathStrokeType(rnd.range(0.2f, 0.35f)));
    }
}

juce::Image renderGlass(float w, float h, float sc, uint32_t seed)
{
    const int W = juce::jmax(2, (int)std::ceil(w * sc)), Hh = juce::jmax(2, (int)std::ceil(h * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, W, Hh, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    Rng rnd(seed);
    const float cx = rnd.range(0.55f, 0.75f) * w, cy = rnd.range(0.45f, 0.7f) * h, a = rnd.range(-0.6f, 0.6f);
    parallelRows(Hh, [&](int y) {
        for (int x = 0; x < W; x++) {
            float ux = (float)x / sc, uy = (float)y / sc;
            /* the lamp in the glass: a soft diagonal band at the upper right, faint */
            float band = std::exp(-std::pow(((ux / w) * 0.9f - (uy / h) * 0.35f - 0.78f) * 6.0f, 2.0f)) * (1.0f - uy / h * 0.6f);
            float u = ((ux - cx) * std::cos(a) + (uy - cy) * std::sin(a)) / 9.0f, v = (-(ux - cx) * std::sin(a) + (uy - cy) * std::cos(a)) / 12.0f;
            float f = printAt(u, v, seed, 14.0f);
            float wipe = 0.35f * smooth(0.55f, 0.8f, fbm(ux * 0.05f, uy * 0.4f, seed + 4u, 3));
            float al = juce::jmax(band * 0.085f, juce::jmax(f * 0.13f, wipe * 0.045f));
            if (al > 0.002f)
                put(bd, x, y, 0.86f, 0.89f, 0.95f, al);
        }
    });
    return img;
}

/* ==================================================================================== the knobs === */
/* A knob seen from above, lit by the key light and the lamp. Each one its own: a little off centre, its cap tilted a
 * hair, its plastic a shade older or newer, and its own years of use (wear 0..1): the grip polished smooth where
 * fingers hold it, the pointer's paint rubbed thin, grime in the grooves and where cap meets collar, a nick or two on
 * its edges, fine arcs scratched by turning, dust. Everything on it turns with it but the light. */
juce::Image renderKnob(float d, KnobStyle style, uint32_t seed, float sc, float angle)
{
    const float m = shadowMargin(d), full = d + 2.0f * m;
    const int S = juce::jmax(4, (int)std::ceil(full * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, S, S, true);
    const float c = (float)S * 0.5f, R = d * 0.5f * sc;
    Rng rnd(seed);
    const float ex = rnd.range(-0.012f, 0.012f), ey = rnd.range(-0.012f, 0.012f);
    const float tx = rnd.range(-0.03f, 0.03f), ty = rnd.range(-0.03f, 0.03f);
    const float yel = rnd.range(0.0f, 1.0f) * rnd.range(0.0f, 1.0f);
    const float alb = rnd.range(0.86f, 0.91f);
    const float wear = 0.25f + 0.75f * rnd.next() * rnd.range(0.4f, 1.0f);   /* how much it has been played */
    const float kph = rnd.range(0.0f, 6.28f);
    const uint32_t ws = seed * 7u + 3u;
    /* its nicks: where on the edge (in its own frame), how wide */
    float nickA[3], nickW[3];
    const int nNicks = (int)(wear * 3.2f * rnd.next());
    for (int i = 0; i < 3; i++)
        nickA[i] = rnd.range(-3.14f, 3.14f), nickW[i] = rnd.range(0.03f, 0.08f);
    const bool printed = rnd.next() < 0.35f + 0.3f * wear;
    const float pu = rnd.range(-0.3f, 0.3f), pv = rnd.range(-0.3f, 0.3f), pa = rnd.range(0.0f, 3.14f);
    const float ca = std::cos(-angle), sa = std::sin(-angle);
    const int N = 7;
    const float sector = 6.2831853f / (float)N;
    const bool white = style == KS_WHITE;
    /* the geometry (in R): the collar out to 1, the cap inside it */
    const float collarIn = white ? 0.86f : (style == KS_ALU ? 0.70f : 0.66f), apo = 0.76f;
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        parallelRows(S, [&](int y) {
            for (int x = 0; x < S; x++) {
                float accR = 0, accG = 0, accB = 0, shSum = 0;
                int body = 0;
                for (int sy = 0; sy < 2; sy++)
                    for (int sx = 0; sx < 2; sx++) {
                        float px = ((float)x + 0.25f + 0.5f * (float)sx - c) / R - ex, py = ((float)y + 0.25f + 0.5f * (float)sy - c) / R - ey;
                        float rho = std::sqrt(px * px + py * py);
                        if (rho > 1.0f) {
                            /* the panel under it: its soft shadow, darkest where it stands */
                            float sh = dropShadow(px, py, 0.09f, 0.15f, 0.55f, 0.62f) + 0.38f * (1.0f - smooth(1.0f, 1.06f, rho));
                            shSum += clamp01(sh);
                            continue;
                        }
                        body++;
                        float qx = px * ca - py * sa, qy = px * sa + py * ca;       /* its own frame (turned) */
                        float th = std::atan2(qx, -qy);                                /* 0: its pointer */
                        float pth = std::atan2(py, px), ct = std::cos(pth), st = std::sin(pth);
                        float r, g, b;
                        /* the cap's outline: a heptagon, corners rounded (the white ones); a circle (the black ones) */
                        float edgeR, hmin = 0.0f, loc = 0.0f;
                        if (white) {
                            loc = std::fmod(th + sector * 0.5f + 62.83185f, sector) - sector * 0.5f;
                            float rp = apo / std::cos(loc), rc = collarIn - 0.015f, k = 0.10f;
                            hmin = clamp01(0.5f + 0.5f * (rc - rp) / k);
                            edgeR = rc * (1.0f - hmin) + rp * hmin - k * hmin * (1.0f - hmin);
                        } else
                            edgeR = collarIn;
                        if (rho > edgeR) {
                            /* ---- the collar: a knurled ring falling away to the panel, grime deep in its grooves */
                            float t = (rho - edgeR) / (1.0f - edgeR);
                            float a = 0.35f + 0.95f * t * t + (rho > 0.96f ? (rho - 0.96f) * 9.0f : 0.0f);
                            float ph = th * (white ? 40.0f : 30.0f) + kph;
                            float ridge = std::sin(ph);
                            float knurl = smooth(0.0f, 0.25f, t) * (1.0f - smooth(0.85f, 1.0f, t));
                            float tilt = 0.65f * ridge * knurl;
                            V3 n = norm3({std::sin(a) * ct - tilt * st, std::sin(a) * st + tilt * ct, std::cos(a)});
                            float diff = (dot3(n, L) + 0.3f) / 1.3f;
                            float groove = knurl * (0.5f - 0.5f * ridge);                  /* deep in a groove */
                            float ao = 1.0f - 0.32f * groove - 0.3f * (1.0f - smooth(0.0f, 0.18f, t));
                            /* the ridges' tips: polished by fingers (more on a worn knob) */
                            float tip = knurl * smooth(0.6f, 0.95f, ridge);
                            float gloss = 0.08f + 0.35f * wear * tip;
                            float spec = gloss * std::pow(juce::jmax(0.0f, dot3(n, H)), 18.0f + 40.0f * wear * tip)
                                         + 0.6f * gloss * std::pow(juce::jmax(0.0f, dot3(n, HL)), 50.0f);
                            float dirt = groove * (0.15f + 0.45f * wear) * smooth(0.35f, 0.7f, fbm(qx * 9.0f, qy * 9.0f, ws, 3));
                            if (white) {
                                float base = alb * 0.95f;
                                r = base * (0.6f + 0.4f * diff) * ao + spec;
                                g = base * 0.985f * (0.6f + 0.4f * diff) * ao + spec;
                                b = base * (0.95f - 0.07f * yel) * (0.6f + 0.4f * diff) * ao + spec;
                                r += (0.33f - r) * dirt;
                                g += (0.31f - g) * dirt;
                                b += (0.28f - b) * dirt;
                            } else {
                                float v = (0.03f + 0.075f * diff) * ao + spec;
                                v += 0.05f * std::pow(1.0f - n.z, 3.0f);
                                r = v + dirt * 0.06f;
                                g = v * 1.01f + dirt * 0.058f;
                                b = v * 1.04f + dirt * 0.055f;
                            }
                        } else if (white) {
                            /* ---- the white cap: a soft-touch top, dished a little, its faceted sides */
                            float in = edgeR - rho;
                            float faceA = th - loc;
                            float ox = std::sin(faceA) * hmin + std::sin(th) * (1.0f - hmin);
                            float oy = -std::cos(faceA) * hmin - std::cos(th) * (1.0f - hmin);
                            float wx = ox * ca + oy * sa, wy = -ox * sa + oy * ca;      /* outward, in the panel's frame */
                            /* the plastic's fine grain, and its slow unevenness */
                            float gx = fbm(qx * 26.0f, qy * 26.0f, seed + 21u, 2) - 0.5f, gy = fbm(qx * 26.0f + 7.0f, qy * 26.0f, seed + 21u, 2) - 0.5f;
                            const float bevel = 0.17f;
                            V3 n;
                            float bevelT = 0.0f;
                            if (in < bevel) {
                                bevelT = 1.0f - in / bevel;
                                float a = 0.12f + 1.2f * bevelT * bevelT;
                                n = norm3({std::sin(a) * wx + tx + gx * 0.05f, std::sin(a) * wy + ty + gy * 0.05f, std::cos(a)});
                            } else
                                n = norm3({-px * 0.07f + tx + gx * 0.06f, -py * 0.07f + ty + gy * 0.06f, 1.0f});   /* (dished) */
                            /* where fingers hold it: the facet edges near the rim, polished and a touch greyer */
                            float grip = wear * smooth(0.25f, 0.9f, bevelT) * smooth(0.3f, 0.65f, fbm(qx * 3.0f, qy * 3.0f, ws + 5u, 3));
                            float topWorn = wear * 0.5f * (1.0f - smooth(0.0f, 0.5f, rho)) * smooth(0.45f, 0.7f, fbm(qx * 4.0f, qy * 4.0f, ws + 9u, 3));
                            float rough = 1.0f - 0.8f * juce::jmax(grip, topWorn);
                            float diff = (dot3(n, L) + 0.35f) / 1.35f;
                            float spec = (0.10f + 0.35f * (1.0f - rough)) * std::pow(juce::jmax(0.0f, dot3(n, H)), 14.0f + 60.0f * (1.0f - rough));
                            float lamp = (0.14f + 0.6f * (1.0f - rough)) * std::pow(juce::jmax(0.0f, dot3(n, HL)), 40.0f + 120.0f * (1.0f - rough));
                            float ao = 1.0f - 0.22f * (1.0f - smooth(0.0f, 0.06f, in));
                            float sss = 0.05f * bevelT;                                  /* (light through the plastic's edge) */
                            float v = alb * (0.62f + 0.36f * diff) * ao;
                            r = v + spec + lamp + sss * 1.0f;
                            g = v * 0.985f + spec + lamp + sss * 0.95f;
                            b = v * (0.955f - 0.07f * yel) + spec + lamp + sss * 0.85f;
                            /* the grime: in the corner where the cap meets the collar, more on a worn knob */
                            float grime = (1.0f - smooth(0.0f, 0.05f, in)) * (0.25f + 0.55f * wear) * smooth(0.3f, 0.65f, fbm(qx * 7.0f, qy * 7.0f, ws + 2u, 3));
                            grime += grip * 0.12f;
                            r += (0.42f - r) * grime;
                            g += (0.40f - g) * grime;
                            b += (0.36f - b) * grime;
                            /* nicks on its edge: the plastic chipped, rough and shadowed */
                            for (int i = 0; i < nNicks; i++) {
                                float da = std::fabs(std::remainder(th - nickA[i], 6.2831853f));
                                if (da < nickW[i] && in < 0.05f) {
                                    float k2 = (1.0f - da / nickW[i]) * (1.0f - in / 0.05f);
                                    r *= 1.0f - 0.35f * k2;
                                    g *= 1.0f - 0.36f * k2;
                                    b *= 1.0f - 0.38f * k2;
                                }
                            }
                            /* the pointer: a groove filled with black paint, the paint rubbed thin where fingers go */
                            float along = -qy, across = qx;
                            if (along > 0.2f && along < apo - 0.03f && std::fabs(across) < 0.06f) {
                                float e = smooth(0.06f, 0.035f, std::fabs(across)) * smooth(0.2f, 0.24f, along);
                                float paint = 1.0f - wear * 0.95f * smooth(0.4f, 0.68f, fbm(along * 14.0f, across * 30.0f, ws + 13u, 3))
                                                   * (0.4f + 0.6f * smooth(0.3f, apo, along));
                                float pr = 0.05f + (1.0f - paint) * 0.34f, pg = 0.05f + (1.0f - paint) * 0.33f, pb = 0.055f + (1.0f - paint) * 0.31f;
                                /* the groove's lit lip (towards the light) */
                                float lip = smooth(0.035f, 0.055f, std::fabs(across)) * 0.25f;
                                r = r + (pr - r) * e + lip * 0.1f;
                                g = g + (pg - g) * e + lip * 0.1f;
                                b = b + (pb - b) * e + lip * 0.1f;
                            }
                            if (printed && in > bevel * 0.5f) {
                                float ru = (px - pu) / 0.55f, rv = (py - pv) / 0.7f;
                                float u = ru * std::cos(pa) - rv * std::sin(pa), w2 = ru * std::sin(pa) + rv * std::cos(pa);
                                float f = printAt(u, w2, seed + 11u, 7.0f);
                                r -= f * 0.045f;
                                g -= f * 0.047f;
                                b -= f * 0.052f;
                                float sh = f * 0.06f * std::pow(juce::jmax(0.0f, dot3(n, HL)), 8.0f);
                                r += sh;
                                g += sh;
                                b += sh;
                            }
                        } else {
                            /* ---- the black cap: satin, its edge turned and polished; the master's white line */
                            float in = edgeR - rho;
                            float gx = fbm(qx * 22.0f, qy * 22.0f, seed + 21u, 2) - 0.5f;
                            V3 n = in < 0.06f ? norm3({ct * (1.0f - in / 0.06f) * 0.9f + tx, st * (1.0f - in / 0.06f) * 0.9f + ty, 1.0f})
                                              : norm3({px * 0.08f + tx + gx * 0.05f, py * 0.08f + ty, 1.0f});
                            float worn = wear * smooth(0.4f, 0.7f, fbm(qx * 3.5f, qy * 3.5f, ws + 9u, 3));
                            float diff = juce::jmax(0.0f, dot3(n, L));
                            float spec = (0.2f + 0.2f * worn) * std::pow(juce::jmax(0.0f, dot3(n, H)), 24.0f + 50.0f * worn);
                            float lamp = (0.16f + 0.25f * worn) * std::pow(juce::jmax(0.0f, dot3(n, HL)), 50.0f + 80.0f * worn);
                            float v = 0.045f + 0.06f * diff + spec + lamp;
                            r = v;
                            g = v * 1.01f;
                            b = v * 1.04f;
                            if (style == KS_ALU) {
                                /* ---- a solid aluminium cap, turned on a lathe and bead-brushed: its top a field of
                                 * fine concentric rings that catch the light in two bright wedges (along the light,
                                 * as turned metal does), the room's light above it reflected brighter than the floor
                                 * below; a polished chamfer round its edge; a turned dimple at its centre; the
                                 * pointer an engraved line filled with orange paint */
                                const float chW = 0.055f;
                                const float la = std::atan2(L.y, L.x), lla = std::atan2(LAMP.y, LAMP.x);
                                /* the rings: two scales of grooves, so they read as metal, not as stripes */
                                float rf = rho * R / sc;                                       /* (in panel units) */
                                float rings = 0.35f * (std::sin(rf * 22.0f + fbm(rho * 30.0f, 1.3f, seed + 41u, 2) * 9.0f) * 0.5f + 0.5f)
                                              + 0.65f * fbm(rho * 420.0f, pth * 0.15f, seed + 43u, 2);
                                const float wedge1 = std::pow(std::fabs(std::cos(pth - la)), 14.0f);
                                float m, rr2, gg2, bb2;
                                if (in < chW) {
                                    /* the chamfer: a polished 45 degree ring, mirror-bright where it faces the light */
                                    float t = in / chW;
                                    float a = 0.8f * (1.0f - t * 0.45f);
                                    V3 cn = norm3({std::sin(a) * ct, std::sin(a) * st, std::cos(a)});
                                    float d1 = juce::jmax(0.0f, dot3(cn, L)), sp = std::pow(juce::jmax(0.0f, dot3(cn, H)), 60.0f);
                                    float lp = std::pow(juce::jmax(0.0f, dot3(cn, HL)), 90.0f);
                                    float env = 0.5f + 0.5f * (-cn.y);                         /* (sky above, floor below) */
                                    m = 0.22f + 0.38f * d1 + 0.12f * env + 0.25f * sp + 0.15f * lp;
                                    m *= 0.55f + 0.45f * smooth(0.0f, 0.25f, t);              /* (where it stands on the skirt: a dark seam) */
                                    m *= 0.92f + 0.08f * fbm(pth * 30.0f, t * 4.0f, seed + 45u, 2);
                                    /* the edge where chamfer meets top: a hairline of light */
                                    m += 0.25f * smooth(0.75f, 1.0f, t) * (0.5f + 0.5f * std::cos(pth - la));
                                    rr2 = m; gg2 = m * 1.0f; bb2 = m * 1.03f;
                                } else {
                                    /* the top: almost flat, a whisper of a dome */
                                    float wedge2 = 0.55f * std::pow(std::fabs(std::cos(pth - lla)), 22.0f);
                                    float wedge = (wedge1 + wedge2) * (0.35f + 0.65f * smooth(0.0f, 0.5f, rho));
                                    float env = 0.5f - 0.5f * py;                               /* (the room: brighter above) */
                                    /* matte: bead-blasted over the turning, so no mirror wedges - the light only lifts the
                                     * rings a touch on its side */
                                    float base = 0.51f + 0.08f * env + 0.08f * std::cos(pth - la) * smooth(0.0f, 0.8f, rho);
                                    float sheen = 0.06f * wedge * rings;
                                    m = base + sheen + 0.09f * (rings - 0.5f) + 0.04f * lamp;
                                    /* fingers: dull, slightly darker patches where it is held (on a worn knob) */
                                    float dull = worn * smooth(0.5f, 0.85f, fbm(qx * 4.0f, qy * 4.0f, ws + 17u, 3));
                                    m = m * (1.0f - 0.10f * dull) + 0.04f * dull - 0.6f * sheen * dull * 0.5f;
                                    /* the turned dimple at the centre */
                                    float dr = rho / 0.07f;
                                    if (dr < 1.0f) {
                                        float sh = std::cos(pth - la);
                                        m += (dr > 0.7f ? 0.04f * sh : -0.02f * sh) * (1.0f - dr * 0.3f);
                                    }
                                    rr2 = m; gg2 = m * 1.003f; bb2 = m * 1.035f;
                                }
                                r = rr2;
                                g = gg2;
                                b = bb2;
                                /* the pointer: engraved from near the centre to the chamfer, filled with orange paint
                                 * (its groove's lower wall in shadow, the paint rubbed thin on a worn knob) */
                                float along = -qy, across = qx;
                                const float hw = 0.046f, a0 = 0.16f, a1 = edgeR - chW + 0.01f;   /* (wide and long: readable at a glance) */
                                /* (a slot with rounded ends: the distance to its centre line) */
                                float ca2 = juce::jlimit(a0, a1, along), dd = std::sqrt(across * across + (along - ca2) * (along - ca2));
                                if (dd < hw + 0.035f) {
                                    float e = 1.0f - smooth(hw - 0.006f, hw + 0.006f, dd);
                                    /* a dark engraved border round the paint, so the line stands out on the bright metal */
                                    float border = smooth(hw + 0.032f, hw + 0.012f, dd) * (1.0f - e);
                                    r -= border * 0.38f;
                                    g -= border * 0.38f;
                                    b -= border * 0.36f;
                                    /* the slot's walls: the one facing the light lit, the other in shadow, a thin dark
                                     * line where paint meets metal */
                                    float side = across * std::cos(la) + (along - ca2) * std::sin(la);
                                    float rim = smooth(hw + 0.02f, hw, dd) * (1.0f - e);
                                    r -= rim * (side < 0.0f ? 0.25f : -0.12f);
                                    g -= rim * (side < 0.0f ? 0.25f : -0.12f);
                                    b -= rim * (side < 0.0f ? 0.25f : -0.12f);
                                    float paint = 1.0f - wear * 0.18f * smooth(0.5f, 0.75f, fbm(along * 14.0f, across * 30.0f, ws + 13u, 3));
                                    /* the paint: lacquer orange, a soft gloss along it, sunk a little (its lit edge) */
                                    float gl = 0.05f * std::pow(juce::jmax(0.0f, 1.0f - std::fabs(across) / hw), 2.0f);
                                    float inner = smooth(0.0f, hw, dd) * (side < 0.0f ? -0.10f : 0.05f);
                                    float pr = (1.00f * paint + 0.42f * (1.0f - paint)) + gl + inner;
                                    float pg = (0.60f * paint + 0.42f * (1.0f - paint)) + gl * 0.7f + inner;
                                    float pb = (0.16f * paint + 0.43f * (1.0f - paint)) + gl * 0.4f + inner;
                                    r = r + (pr - r) * e;
                                    g = g + (pg - g) * e;
                                    b = b + (pb - b) * e;
                                }
                            } else if (style == KS_BLACK_POINTER) {
                                float along = -qy, across = qx;
                                if (along > 0.16f && along < edgeR - 0.05f && std::fabs(across) < 0.05f) {
                                    float e = smooth(0.05f, 0.03f, std::fabs(across));
                                    float paint = 1.0f - wear * 0.6f * smooth(0.5f, 0.75f, fbm(along * 14.0f, across * 30.0f, ws + 13u, 3));
                                    r = r + (0.86f * paint + 0.1f - r) * e;
                                    g = g + (0.85f * paint + 0.1f - g) * e;
                                    b = b + (0.82f * paint + 0.1f - b) * e;
                                }
                            }
                        }
                        accR += r;
                        accG += g;
                        accB += b;
                    }
                float shadowA = shSum / 4.0f, cov = (float)body / 4.0f;
                if (body > 0) {
                    float r = accR / (float)body, g = accG / (float)body, b = accB / (float)body;
                    float a = cov + shadowA * (1.0f - cov);
                    float k = a > 0.0f ? cov / a : 0.0f;
                    put(bd, x, y, r * k, g * k, b * k, a);
                } else if (shadowA > 0.002f)
                    put(bd, x, y, 0.08f, 0.07f, 0.06f, shadowA);
            }
    });
    }
    juce::Graphics g(img);
    /* the arcs scratched into its top by turning (they turn with it): fine, pale on black, grey on white */
    {
        const float capR = white ? apo * 0.92f : collarIn * 0.95f;
        int n = (int)(wear * 7.0f * rnd.range(0.4f, 1.0f));
        for (int i = 0; i < n; i++) {
            float rr = rnd.range(0.25f, capR) * R, a0 = rnd.range(0.0f, 6.28f) - angle, len = rnd.range(0.25f, 0.9f);
            juce::Path p;
            p.addCentredArc(c + ex * R, c + ey * R, rr, rr, 0.0f, a0, a0 + len, true);
            g.setColour(white ? juce::Colour::fromFloatRGBA(0.35f, 0.34f, 0.31f, rnd.range(0.05f, 0.12f))
                              : juce::Colours::white.withAlpha(rnd.range(0.04f, 0.10f)));
            g.strokePath(p, juce::PathStrokeType(rnd.range(0.25f, 0.45f) * sc));
        }
    }
    /* dust: a speck or two on the cap, more caught in the collar */
    int nd = (int)(rnd.next() * 3.0f + wear * 3.0f);
    for (int i = 0; i < nd; i++) {
        bool inCollar = i >= 2 || rnd.next() < 0.5f;
        float a = rnd.range(0.0f, 6.28f), rr = (inCollar ? rnd.range(collarIn + 0.02f, 0.97f) : rnd.range(0.1f, apo * 0.9f)) * R;
        float px = c + std::cos(a) * rr, py = c + std::sin(a) * rr, s = rnd.range(0.18f, 0.42f) * sc;
        g.setColour(juce::Colours::black.withAlpha(0.1f));
        g.fillEllipse(px - s + s * 0.5f, py - s + s * 0.7f, 2 * s, 2 * s);
        float tone = white ? rnd.range(0.55f, 0.7f) : rnd.range(0.55f, 0.72f);
        g.setColour(juce::Colour::fromFloatRGBA(tone, tone * 0.98f, tone * 0.94f, rnd.range(0.35f, 0.7f)));
        g.fillEllipse(px - s, py - s, 2 * s, 2 * s);
    }
    juce::ignoreUnused(pu, pv);
    return img;
}

/* ================================================================================= the buttons === */
juce::Image renderRectButton(float w, float h, uint32_t seed, float sc, juce::Colour lit, float litAmount, bool dark)
{
    const float m = shadowMargin(h) + (litAmount > 0.0f ? h * 0.35f : 0.0f);
    const int SW = juce::jmax(4, (int)std::ceil((w + 2 * m) * sc)), SH = juce::jmax(4, (int)std::ceil((h + 2 * m) * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, SW, SH, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float cx = (float)SW * 0.5f, cy = (float)SH * 0.5f, U = sc;
    const float hw = w * 0.5f, hh = h * 0.5f, rad = h * 0.16f;
    Rng rnd(seed);
    const float tone = rnd.range(-0.015f, 0.015f);
    const float lr = lit.getFloatRed(), lg = lit.getFloatGreen(), lb = lit.getFloatBlue();
    parallelRows(SH, [&](int y) {
        for (int x = 0; x < SW; x++) {
            float r = 0, g = 0, b = 0, sh = 0, glow = 0;
            int body = 0;
            for (int sy = 0; sy < 2; sy++)
                for (int sx = 0; sx < 2; sx++) {
                    float px = ((float)x + 0.25f + 0.5f * (float)sx - cx) / U, py = ((float)y + 0.25f + 0.5f * (float)sy - cy) / U;
                    float dd = boxDist(px, py, hw, hh, rad);
                    if (dd > 0.0f) {
                        /* the gap round it in the panel (dark), its shadow, its light leaking out when lit */
                        float gap = dd < 0.9f ? 0.55f : 0.0f;
                        sh += clamp01(juce::jmax(gap, boxShadow(px, py, hw, hh, rad, 0.9f, 1.4f, 3.5f, 0.45f)));
                        if (litAmount > 0.0f)
                            glow += litAmount * 0.45f * std::exp(-dd * 0.5f);
                        continue;
                    }
                    body++;
                    /* the rubber: a soft rounded top */
                    float in = -dd, bevel = juce::jmin(3.2f, hh * 0.45f);
                    float ex = px - juce::jlimit(-hw + rad + bevel, hw - rad - bevel, px), ey = py - juce::jlimit(-hh + rad + bevel, hh - rad - bevel, py);
                    float el = std::sqrt(ex * ex + ey * ey);
                    V3 n{0, 0, 1};
                    if (in < bevel && el > 0.0f) {
                        float t = 1.0f - in / bevel, a = 1.1f * t * t;
                        n = norm3({std::sin(a) * ex / el, std::sin(a) * ey / el, std::cos(a)});
                    }
                    float diff = (dot3(n, L) + 0.5f) / 1.5f;
                    float spec = 0.10f * std::pow(juce::jmax(0.0f, dot3(n, H)), 12.0f);
                    float lamp = 0.10f * std::pow(juce::jmax(0.0f, dot3(n, HL)), 30.0f);
                    float grain = (h01(x * 2 + sx, y * 2 + sy, seed) - 0.5f) * 0.025f;
                    float vr, vg, vb;
                    if (dark) {
                        vr = 0.26f, vg = 0.27f, vb = 0.29f;
                    } else {
                        vr = 0.67f + tone, vg = 0.70f + tone, vb = 0.73f + tone;
                    }
                    float k = 0.72f + 0.3f * diff;
                    float rr = vr * k + spec + lamp + grain, gg = vg * k + spec + lamp + grain, bb = vb * k + spec + lamp + grain;
                    if (litAmount > 0.0f) {
                        /* the light through the rubber: brightest in its middle, its colour */
                        float e = litAmount * (0.75f + 0.25f * smooth(0.0f, juce::jmin(hw, hh), in));
                        rr = rr * (1.0f - e) + (lr * 0.9f + 0.18f) * e * (0.85f + 0.2f * diff) + spec;
                        gg = gg * (1.0f - e) + (lg * 0.9f + 0.18f) * e * (0.85f + 0.2f * diff) + spec;
                        bb = bb * (1.0f - e) + (lb * 0.9f + 0.18f) * e * (0.85f + 0.2f * diff) + spec;
                    }
                    r += rr;
                    g += gg;
                    b += bb;
                }
            float cov = (float)body / 4.0f, sa = sh / 4.0f, ga = glow / 4.0f;
            if (body > 0) {
                float a = cov + sa * (1.0f - cov), k = cov / a;
                put(bd, x, y, r / (float)body * k, g / (float)body * k, b / (float)body * k, a);
            } else if (ga > 0.004f && sa < 0.5f)
                put(bd, x, y, lr, lg, lb, juce::jmin(0.6f, ga) * (1.0f - sa));
            else if (sa > 0.002f)
                put(bd, x, y, 0.08f, 0.07f, 0.06f, sa);
        }
    });
    return img;
}

juce::Image renderRoundButton(float d, uint32_t seed, float sc, juce::Colour ring, juce::Colour lit, float litAmount, bool dark)
{
    const float m = shadowMargin(d) + d * 0.35f;
    const int S = juce::jmax(4, (int)std::ceil((d + 2 * m) * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, S, S, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float c = (float)S * 0.5f, R = d * 0.5f * sc;
    Rng rnd(seed);
    const float tone = rnd.range(-0.015f, 0.015f);
    const bool hasRing = !ring.isTransparent();
    parallelRows(S, [&](int y) {
        for (int x = 0; x < S; x++) {
            float r = 0, g = 0, b = 0, sh = 0, rg = 0, glow = 0;
            int body = 0;
            for (int sy = 0; sy < 2; sy++)
                for (int sx = 0; sx < 2; sx++) {
                    float px = ((float)x + 0.25f + 0.5f * (float)sx - c) / R, py = ((float)y + 0.25f + 0.5f * (float)sy - c) / R;
                    float rho = std::sqrt(px * px + py * py);
                    if (rho > 1.0f) {
                        float gap = rho < 1.06f ? 0.6f : 0.0f;
                        sh += clamp01(juce::jmax(gap, dropShadow(px, py, 0.06f, 0.1f, 0.35f, 0.45f)));
                        if (hasRing && rho > 1.12f && rho < 1.32f)
                            rg += smooth(1.12f, 1.14f, rho) * (1.0f - smooth(1.30f, 1.32f, rho));
                        if (litAmount > 0.0f)
                            glow += litAmount * 0.5f * std::exp(-(rho - 1.0f) * 3.0f);
                        continue;
                    }
                    body++;
                    V3 n = norm3({px * 0.55f, py * 0.55f, std::sqrt(juce::jmax(0.05f, 1.0f - 0.5f * rho * rho))});
                    float diff = (dot3(n, L) + 0.5f) / 1.5f;
                    float spec = 0.12f * std::pow(juce::jmax(0.0f, dot3(n, H)), 14.0f) + 0.12f * std::pow(juce::jmax(0.0f, dot3(n, HL)), 40.0f);
                    float v = dark ? 0.22f : 0.68f + tone;
                    float k = 0.72f + 0.3f * diff;
                    float rr = v * k + spec, gg = v * 1.03f * k + spec, bb = v * 1.07f * k + spec;
                    if (litAmount > 0.0f) {
                        float e = litAmount * (0.8f + 0.2f * (1.0f - rho));
                        rr = rr * (1.0f - e) + (lit.getFloatRed() * 0.9f + 0.15f) * e + spec;
                        gg = gg * (1.0f - e) + (lit.getFloatGreen() * 0.9f + 0.15f) * e + spec;
                        bb = bb * (1.0f - e) + (lit.getFloatBlue() * 0.9f + 0.15f) * e + spec;
                    }
                    r += rr;
                    g += gg;
                    b += bb;
                }
            float cov = (float)body / 4.0f, sa = sh / 4.0f, ra = rg / 4.0f, ga = glow / 4.0f;
            if (body > 0) {
                float a = cov + sa * (1.0f - cov), k = cov / a;
                put(bd, x, y, r / (float)body * k, g / (float)body * k, b / (float)body * k, a);
            } else if (ra > 0.0f) {
                /* the printed ring: the paint's sheen in it, worn a little in places */
                float wear = smooth(0.62f, 0.8f, fbm((float)x * 0.2f, (float)y * 0.2f, seed + 3u, 3));
                put(bd, x, y, ring.getFloatRed(), ring.getFloatGreen(), ring.getFloatBlue(), ra * (1.0f - 0.5f * wear));
            } else if (ga > 0.004f && sa < 0.5f)
                put(bd, x, y, lit.getFloatRed(), lit.getFloatGreen(), lit.getFloatBlue(), juce::jmin(0.6f, ga));
            else if (sa > 0.002f)
                put(bd, x, y, 0.08f, 0.07f, 0.06f, sa);
        }
    });
    return img;
}

/* ==================================================================================== the pads === */
juce::Image renderPad(float w, float h, uint32_t seed, float sc, float glow)
{
    const float m = 6.0f;
    const int SW = juce::jmax(4, (int)std::ceil((w + 2 * m) * sc)), SH = juce::jmax(4, (int)std::ceil((h + 2 * m) * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, SW, SH, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float cx = (float)SW * 0.5f, cy = (float)SH * 0.5f;
    const float hw = w * 0.5f, hh = h * 0.5f;
    /* the well in the panel (a bezel lit white-blue from below), the pad in it */
    const float wellR = 11.0f, padIn = 3.0f, padR = 9.0f;
    Rng rnd(seed);
    const float worn = rnd.range(0.0f, 1.0f);
    parallelRows(SH, [&](int y) {
        for (int x = 0; x < SW; x++) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int sy = 0; sy < 2; sy++)
                for (int sx = 0; sx < 2; sx++) {
                    float px = ((float)x + 0.25f + 0.5f * (float)sx - cx) / sc, py = ((float)y + 0.25f + 0.5f * (float)sy - cy) / sc;
                    float dWell = boxDist(px, py, hw, hh, wellR);
                    if (dWell > 0.0f) {
                        float sh = boxShadow(px, py, hw, hh, wellR, 0.0f, 0.0f, 3.0f, 0.25f);
                        float gl = 0.35f + 0.65f * glow;
                        float e = gl * 0.30f * std::exp(-dWell * 0.8f);
                        r += 0.75f * e;
                        g += 0.85f * e;
                        b += 1.0f * e;
                        a += juce::jmax(sh, e);
                        continue;
                    }
                    float dPad = boxDist(px, py, hw - padIn, hh - padIn, padR);
                    if (dPad > 0.0f) {
                        /* the backlight between the well's wall and the pad: white with a cold tint, stronger when hit */
                        float t = dPad / padIn;
                        float gl = (0.9f + 0.25f * glow) * (1.0f - 0.45f * t);
                        float side = 0.85f + 0.15f * (py / hh);              /* (the LED's lower) */
                        r += (0.78f * gl + 0.12f) * side;
                        g += (0.88f * gl + 0.13f) * side;
                        b += (1.0f * gl + 0.16f) * side;
                        a += 1.0f;
                        continue;
                    }
                    /* the pad: black silicone, a soft dome, a fine matte texture; shinier where struck */
                    float in = -dPad, bevel = 4.0f;
                    /* the dome's slope: outward, along the hexagon's own edge */
                    float ex = boxDist(px + 0.5f, py, hw - padIn, hh - padIn, padR) - boxDist(px - 0.5f, py, hw - padIn, hh - padIn, padR);
                    float ey = boxDist(px, py + 0.5f, hw - padIn, hh - padIn, padR) - boxDist(px, py - 0.5f, hw - padIn, hh - padIn, padR);
                    float el = std::sqrt(ex * ex + ey * ey);
                    V3 n{0, 0, 1};
                    if (in < bevel && el > 0.0f) {
                        float tt = 1.0f - in / bevel, an = 1.0f * tt * tt;
                        n = norm3({std::sin(an) * ex / el, std::sin(an) * ey / el, std::cos(an)});
                    }
                    float tex = fbm(px * 0.9f, py * 0.9f, seed, 2);
                    n = norm3({n.x + (tex - 0.5f) * 0.15f, n.y + (fbm(px * 0.9f + 5.0f, py * 0.9f, seed, 2) - 0.5f) * 0.15f, n.z});
                    float struck = worn * std::exp(-(px * px + (py + 6.0f) * (py + 6.0f)) / (hw * hw * 0.35f));
                    /* the honeycomb moulded into the silicone (an insect's): shallow grooves between the cells, worn
                     * smoother where the pad is struck most */
                    float groove = 0.0f;
                    if (in > bevel * 0.6f) {
                        const float hs = 6.2f, r3 = 1.7320508f;
                        float bestD = 1e9f, lx = 0.0f, ly = 0.0f;
                        int ci = (int)std::floor(px / (1.5f * hs));
                        for (int i = ci - 1; i <= ci + 1; i++) {
                            float cxh = (float)i * 1.5f * hs, off = (i & 1) ? r3 * hs * 0.5f : 0.0f;
                            int cj = (int)std::floor((py - off) / (r3 * hs));
                            for (int j = cj - 1; j <= cj + 1; j++) {
                                float cyh = (float)j * r3 * hs + off, dx = px - cxh, dy = py - cyh, dd = dx * dx + dy * dy;
                                if (dd < bestD) bestD = dd, lx = dx, ly = dy;
                            }
                        }
                        float inner = r3 * 0.5f * hs - juce::jmax(std::fabs(ly), std::fabs(lx) * r3 * 0.5f + std::fabs(ly) * 0.5f);
                        float depth = (1.0f - smooth(0.0f, 0.9f, inner)) * (1.0f - 0.7f * struck) * smooth(bevel * 0.6f, bevel * 1.6f, in);
                        float ll = std::sqrt(lx * lx + ly * ly) + 1e-4f;
                        n = norm3({n.x + 0.35f * depth * lx / ll, n.y + 0.35f * depth * ly / ll, n.z});
                        groove = depth;
                    }
                    float diff = juce::jmax(0.0f, dot3(n, L));
                    float spec = (0.05f + 0.1f * struck) * std::pow(juce::jmax(0.0f, dot3(n, H)), 8.0f);
                    float lamp = (0.06f + 0.12f * struck) * std::pow(juce::jmax(0.0f, dot3(n, HL)), 20.0f);
                    float rim = (1.0f - smooth(0.0f, 2.5f, in)) * (0.25f + 0.4f * glow);   /* the backlight on its edge */
                    /* light silicone, warm grey like the knobs' caps (a little darker where worn by fingers) */
                    float v = (0.56f + 0.22f * diff + spec * 1.6f + lamp * 1.4f - 0.05f * struck) * (1.0f - 0.07f * groove);
                    r += v * 1.0f + rim * 0.25f;
                    g += v * 0.975f + rim * 0.3f;
                    b += v * 0.92f + rim * 0.38f;
                    a += 1.0f;
                }
            if (a > 0.0f) {
                float al = a / 4.0f;
                put(bd, x, y, r / 4.0f / al, g / 4.0f / al, b / 4.0f / al, al);
            }
        }
    });
    return img;
}
} // namespace dfui
