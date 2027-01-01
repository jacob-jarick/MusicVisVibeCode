#include "LineRacerVis.h"
#include "../Config.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

using namespace DirectX;

namespace {
    constexpr float PI = 3.14159265f;

    constexpr float MIN_SPEED = 50.0f;
    constexpr float MAX_SPEED = 250.0f;
    constexpr float SPEED_STEP = 10.0f;
    constexpr float BASE_SCROLL = 0.3f;  // Per second at 100%

    // Terrain
    constexpr float SPACING = 0.01f;
    constexpr float GROUND_MIN = 0.12f;
    constexpr float GROUND_MAX = 0.55f;
    constexpr float SMOOTH_TIME = 0.3f;           // Per smoothing stage
    constexpr float MIN_SMOOTH_DISTANCE = 0.08f;  // Keeps hills from getting too tight at low speeds
    constexpr float BASE_RISE = 0.55f;
    constexpr float RISE_PER_SPEED = 0.9f;
    constexpr float MAX_FALL = 1.6f;

    // Loudness
    constexpr float SILENCE_DB = -40.0f;
    constexpr float MIN_RANGE_DB = 12.0f;
    constexpr float STALE_TIME = 0.2f;
    constexpr float WINDOW_INTERVAL = 0.1f;

    // Buggy
    constexpr float STEP = 1.0f / 240.0f;
    constexpr float GRAVITY = 0.7f;
    constexpr float ENGINE_MAX = 0.42f;  // Less than gravity's pull on the steepest climb
    constexpr float BRAKE_MAX = 0.45f;
    constexpr float THROTTLE_GAIN = 4.0f;
    constexpr float CENTRE_GAIN = 0.8f;
    constexpr float JUMP_SPEED = 0.4f;
    constexpr float HALF_LENGTH = 0.065f;
    constexpr float WHEEL_BASE = 0.08f;
    constexpr float WHEEL_RADIUS = 0.022f;
    constexpr float SUSPENSION = 0.012f;    // Gaps smaller than this do not count as air
    constexpr float AIR_TORQUE = 6.0f;      // How hard the driver can level out mid air
    constexpr float MAX_SPIN = 7.0f;
    constexpr float CRASH_ANGLE = 60.0f * PI / 180.0f;
    constexpr float SPAWN_HEIGHT = 1.1f;

    constexpr float DAY_LENGTH = 180.0f;
    constexpr float START_PHASE = 0.3f;  // 0 = midnight, 0.5 = noon

    // Three pastel palettes: sky top, sky bottom, ground, edge, buggy body, buggy trim
    struct Colors6 { XMFLOAT4 c[6]; };
    struct Palette { Colors6 day, night; };

    const Palette PALETTES[] = {
        {   // Sakura
            {{{0.62f, 0.80f, 0.98f, 1}, {1.00f, 0.87f, 0.90f, 1}, {0.68f, 0.88f, 0.70f, 1},
              {0.40f, 0.70f, 0.50f, 1}, {1.00f, 0.55f, 0.66f, 1}, {1.00f, 0.95f, 0.80f, 1}}},
            {{{0.08f, 0.08f, 0.22f, 1}, {0.34f, 0.24f, 0.44f, 1}, {0.16f, 0.24f, 0.30f, 1},
              {0.48f, 0.72f, 0.70f, 1}, {0.90f, 0.48f, 0.66f, 1}, {0.90f, 0.86f, 0.90f, 1}}}
        },
        {   // Peach
            {{{0.99f, 0.76f, 0.66f, 1}, {1.00f, 0.94f, 0.78f, 1}, {0.86f, 0.72f, 0.90f, 1},
              {0.62f, 0.48f, 0.76f, 1}, {0.42f, 0.76f, 0.80f, 1}, {1.00f, 0.96f, 0.92f, 1}}},
            {{{0.14f, 0.07f, 0.20f, 1}, {0.46f, 0.24f, 0.34f, 1}, {0.24f, 0.17f, 0.36f, 1},
              {0.72f, 0.58f, 0.90f, 1}, {0.38f, 0.66f, 0.76f, 1}, {0.90f, 0.88f, 0.94f, 1}}}
        },
        {   // Mint
            {{{0.66f, 0.92f, 0.86f, 1}, {0.94f, 0.98f, 0.88f, 1}, {0.98f, 0.82f, 0.64f, 1},
              {0.84f, 0.58f, 0.44f, 1}, {0.64f, 0.58f, 0.90f, 1}, {1.00f, 0.92f, 0.96f, 1}}},
            {{{0.03f, 0.12f, 0.17f, 1}, {0.13f, 0.30f, 0.36f, 1}, {0.34f, 0.21f, 0.24f, 1},
              {0.94f, 0.66f, 0.55f, 1}, {0.60f, 0.52f, 0.86f, 1}, {0.88f, 0.90f, 0.96f, 1}}}
        }
    };
    constexpr int NUM_PALETTES = sizeof(PALETTES) / sizeof(PALETTES[0]);

    XMFLOAT4 Mix(const XMFLOAT4& a, const XMFLOAT4& b, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    XMFLOAT4 WithAlpha(XMFLOAT4 color, float alpha) {
        color.w = alpha;
        return color;
    }

    float WrapAngle(float angle) {
        return std::remainder(angle, 2.0f * PI);
    }
}

bool LineRacerVis::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) {
    m_device = device;
    m_context = context;
    m_width = width;
    m_height = height;
    m_aspect = width / (float)height;

    // A-weighting approximates how loud each frequency sounds. Assumes 48 kHz (93.75 Hz per bin).
    m_weights[0] = 0.0f;
    for (int i = 1; i < 256; i++) {
        double f2 = pow(i * 48000.0 / 512.0, 2.0);
        double response = (12194.0 * 12194.0 * f2 * f2) /
            ((f2 + 20.6 * 20.6) * sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
        double gain = response * 1.2589;  // +2 dB, so 1 kHz is unity
        m_weights[i] = (float)(gain * gain);
    }

    m_heights.assign((size_t)ceilf(m_aspect / SPACING) + 2, GROUND_MIN);
    m_targetHeight = GROUND_MIN;
    m_smoothedHeight = GROUND_MIN;
    m_dayTime = START_PHASE * DAY_LENGTH;

    std::mt19937 rng(2024);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    m_stars.resize(120);
    for (auto& star : m_stars) {
        star.x = unit(rng) * m_aspect;
        star.y = 0.35f + unit(rng) * 0.65f;
        star.size = 0.0012f + unit(rng) * unit(rng) * 0.003f;
        star.twinkle = unit(rng) * 2.0f * PI;
    }

    Respawn();
    return true;
}

void LineRacerVis::Cleanup() {
    // No custom resources to clean up
}

float LineRacerVis::GetScrollSpeed() const {
    return BASE_SCROLL * m_speed / 100.0f;
}

void LineRacerVis::SampleLoudness(float deltaTime, const AudioData& audioData) {
    int newFrames = 0;
    if (m_lastHistoryIndex >= 0) {
        newFrames = (audioData.historyIndex - m_lastHistoryIndex + 60) % 60;
    }
    m_lastHistoryIndex = audioData.historyIndex;

    if (newFrames > 0) {
        m_staleTime = 0.0f;
        float energy = 0.0f;
        for (int frame = 0; frame < newFrames; frame++) {
            const float* spectrum = audioData.History[(audioData.historyIndex - frame + 60) % 60];
            for (int bin = 1; bin < 256; bin++) {
                float power = spectrum[bin] * spectrum[bin];  // Spectrum is sqrt(magnitude)
                energy += power * power * m_weights[bin];
            }
        }
        m_loudness = 10.0f * log10f(energy / newFrames + 1e-12f);
    } else {
        m_staleTime += deltaTime;
    }

    // Loopback capture stops delivering data when nothing plays, so stale data means silence
    if (!audioData.playing || m_staleTime > STALE_TIME || m_loudness < SILENCE_DB) {
        m_targetHeight = GROUND_MIN;
        return;
    }

    m_windowTimer += deltaTime;
    if (m_windowTimer >= WINDOW_INTERVAL || m_windowCount == 0) {
        m_windowTimer = 0.0f;
        m_window[m_windowNext] = m_loudness;
        m_windowNext = (m_windowNext + 1) % WINDOW_SAMPLES;
        m_windowCount = std::min(m_windowCount + 1, WINDOW_SAMPLES);
    }

    // Place the loudness within the recent range, so hills show up at any volume
    float low = m_loudness;
    float high = m_loudness;
    for (int i = 0; i < m_windowCount; i++) {
        low = std::min(low, m_window[i]);
        high = std::max(high, m_window[i]);
    }
    float range = std::max(high - low, MIN_RANGE_DB);
    float level = std::clamp(0.5f + (m_loudness - (low + high) * 0.5f) / range, 0.0f, 1.0f);
    m_targetHeight = GROUND_MIN + level * (GROUND_MAX - GROUND_MIN);
}

float LineRacerVis::HeightAt(float x) const {
    float position = std::clamp((x + m_offset) / SPACING, 0.0f, (float)(m_heights.size() - 1));
    size_t index = std::min((size_t)position, m_heights.size() - 2);
    float t = position - index;
    return m_heights[index] + (m_heights[index + 1] - m_heights[index]) * t;
}

float LineRacerVis::SlopeAt(float x, float reach) const {
    return (HeightAt(x + reach) - HeightAt(x - reach)) / (reach * 2.0f);
}

// Looks a short way along the free flight path from here
bool LineRacerVis::ArcLeavesGround() const {
    for (float t = 0.05f; t <= 0.4f; t += 0.05f) {
        // The terrain scrolls while the buggy flies, so look vx * t further along it
        float height = m_y + m_vy * t - 0.5f * GRAVITY * t * t;
        if (height - HeightAt(m_x + m_vx * t) > SUSPENSION) return true;
    }
    return false;
}

void LineRacerVis::StepTerrain(float step) {
    m_offset += GetScrollSpeed() * step;
    while (m_offset >= SPACING) {
        m_offset -= SPACING;
        float previous = m_heights.back();
        // Two stages of smoothing round off both the start and the end of a hill
        float distance = std::max(GetScrollSpeed() * SMOOTH_TIME, MIN_SMOOTH_DISTANCE);
        if (m_targetHeight < previous) distance *= 0.5f;  // Sharper drop offs, so there is air to catch
        float follow = 1.0f - expf(-SPACING / distance);
        m_smoothedHeight += (m_targetHeight - m_smoothedHeight) * follow;
        // Faster scrolling allows steeper climbs
        float maxRise = BASE_RISE + GetScrollSpeed() * RISE_PER_SPEED;
        float rise = std::clamp((m_smoothedHeight - previous) * follow, -MAX_FALL * SPACING, maxRise * SPACING);
        // Points are only ever added and removed, never changed
        m_heights.pop_front();
        m_heights.push_back(previous + rise);
    }
}

void LineRacerVis::Respawn() {
    m_x = m_aspect * 0.5f;
    m_y = SPAWN_HEIGHT;
    m_vx = GetScrollSpeed();
    m_vy = 0.0f;
    m_angle = 0.0f;
    m_spin = 0.0f;
    m_squat = 0.0f;
    m_grounded = false;
    m_fromSky = true;
    m_straining = false;
}

void LineRacerVis::Jump() {
    if (!m_grounded) return;
    m_grounded = false;
    m_straining = false;
    m_vy += JUMP_SPEED;
    m_y += 0.002f;
}

void LineRacerVis::AddPuff(float x, float y, float vx, float vy, float size, float life) {
    if (m_puffs.size() >= 200) return;
    m_puffs.push_back({x, y, vx, vy, 0.0f, life, size});
}

void LineRacerVis::StepBuggy(float step) {
    const float scroll = GetScrollSpeed();

    if (m_grounded) {
        const float angle = atanf(SlopeAt(m_x, SPACING * 2.0f));
        float speed = m_vx * cosf(angle) + m_vy * sinf(angle);

        // The driver aims for the middle of the screen with limited engine and brakes
        float wanted = (scroll + CENTRE_GAIN * (m_aspect * 0.5f - m_x)) / cosf(angle);
        float engine = std::clamp((wanted - speed) * THROTTLE_GAIN, -BRAKE_MAX, ENGINE_MAX);
        m_straining = engine >= ENGINE_MAX && angle > 0.2f;
        speed += (engine - GRAVITY * sinf(angle)) * step;

        m_vx = speed * cosf(angle);
        m_vy = speed * sinf(angle);
        m_wheelTurn -= speed * step / WHEEL_RADIUS;

        // Take off when following the ground would need more downward pull than gravity has, and
        // the arc would clear the ground by more than the suspension can reach
        const float reach = SPACING * 3.0f;
        float curve = (HeightAt(m_x + reach) - 2.0f * HeightAt(m_x) + HeightAt(m_x - reach)) / (reach * reach);
        if (m_vx * m_vx * curve < -GRAVITY && ArcLeavesGround()) {
            m_grounded = false;
            m_straining = false;
        } else {
            m_x += (m_vx - scroll) * step;
            m_y = HeightAt(m_x);
            float target = atanf(SlopeAt(m_x, WHEEL_BASE * 0.5f));
            float change = WrapAngle(target - m_angle) * std::min(1.0f, 30.0f * step);
            m_spin = std::clamp(change / step, -MAX_SPIN, MAX_SPIN);
            m_angle += change;
        }
    }

    if (!m_grounded) {
        m_vy -= GRAVITY * step;
        m_x += (m_vx - scroll) * step;
        m_y += m_vy * step;

        const float slope = SlopeAt(m_x, WHEEL_BASE * 0.5f);
        const float groundAngle = atanf(slope);
        float torque = std::clamp(WrapAngle(groundAngle - m_angle) * 20.0f - m_spin * 4.0f, -AIR_TORQUE, AIR_TORQUE);
        m_spin += torque * step;
        m_angle = WrapAngle(m_angle + m_spin * step);

        const float ground = HeightAt(m_x);
        if (m_y <= ground && m_vy <= m_vx * slope) {  // Only when moving into the ground
            if (!m_fromSky && fabsf(WrapAngle(m_angle - groundAngle)) > CRASH_ANGLE) {
                for (int i = 0; i < 12; i++) {
                    float direction = 2.0f * PI * i / 12.0f;
                    AddPuff(m_x, ground + 0.03f, scroll + cosf(direction) * 0.12f, sinf(direction) * 0.12f, 0.018f, 0.8f);
                }
                Respawn();
                return;
            }
            m_y = ground;
            // Falling speed only partly turns into rolling speed, so a big drop does not fling it away
            m_vx = m_vx * cosf(groundAngle) * cosf(groundAngle);
            m_vy = m_vx * slope;
            m_grounded = true;
            m_fromSky = false;
        } else if (m_y < ground) {
            m_y = ground;
        }
    }

    const bool offLeft = m_x - HALF_LENGTH <= 0.0f;
    const bool offRight = m_x - HALF_LENGTH >= m_aspect;
    if (offLeft || offRight) {
        for (int i = 0; i < 6; i++) {
            float x = offLeft ? 0.02f : m_aspect - 0.02f;
            AddPuff(x, m_y + 0.01f * i, scroll, 0.03f * i, 0.018f, 0.8f);
        }
        Respawn();
    }
}

void LineRacerVis::Step(float step) {
    StepTerrain(step);
    StepBuggy(step);

    m_squat += ((m_straining ? 1.0f : 0.0f) - m_squat) * std::min(1.0f, 8.0f * step);
    m_smokeTimer += step;
    if (m_squat > 0.5f && m_smokeTimer >= 0.06f) {
        m_smokeTimer = 0.0f;
        float x = m_x - cosf(m_angle) * HALF_LENGTH;
        float y = m_y - sinf(m_angle) * HALF_LENGTH + 0.03f;
        AddPuff(x, y, GetScrollSpeed() - 0.08f, 0.05f, 0.012f, 0.9f);
    }

    for (auto& puff : m_puffs) {
        puff.age += step;
        puff.x += (puff.vx - GetScrollSpeed()) * step;
        puff.y += puff.vy * step;
    }
    m_puffs.erase(std::remove_if(m_puffs.begin(), m_puffs.end(),
                                 [](const Puff& puff) { return puff.age >= puff.life; }),
                  m_puffs.end());
}

void LineRacerVis::Simulate(float deltaTime, const AudioData& audioData) {
    m_time += deltaTime;
    m_dayTime += deltaTime;
    SampleLoudness(deltaTime, audioData);

    m_accumulator += deltaTime;
    while (m_accumulator >= STEP) {
        m_accumulator -= STEP;
        Step(STEP);
    }
}

void LineRacerVis::AddTriangle(Point a, Point b, Point c,
                               const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc) {
    auto vertex = [this](Point p, const XMFLOAT4& color) {
        m_vertices.push_back({{p.x / m_aspect * 2.0f - 1.0f, p.y * 2.0f - 1.0f, 0.0f}, color, {-1.0f, -1.0f}});
    };
    vertex(a, ca);
    vertex(b, cb);
    vertex(c, cc);
}

// Corners go around the quad: a -> b -> c -> d
void LineRacerVis::AddQuad(Point a, Point b, Point c, Point d, const XMFLOAT4& color) {
    AddTriangle(a, b, c, color, color, color);
    AddTriangle(a, c, d, color, color, color);
}

void LineRacerVis::AddCircle(Point centre, float radius, const XMFLOAT4& color, int segments) {
    for (int i = 0; i < segments; i++) {
        float a1 = 2.0f * PI * i / segments;
        float a2 = 2.0f * PI * (i + 1) / segments;
        AddTriangle(centre,
                    {centre.x + cosf(a1) * radius, centre.y + sinf(a1) * radius},
                    {centre.x + cosf(a2) * radius, centre.y + sinf(a2) * radius},
                    color, color, color);
    }
}

void LineRacerVis::DrawSky(const Colors& colors, float day, float phase) {
    AddTriangle({0, 1}, {m_aspect, 1}, {m_aspect, 0}, colors.skyTop, colors.skyTop, colors.skyBottom);
    AddTriangle({0, 1}, {m_aspect, 0}, {0, 0}, colors.skyTop, colors.skyBottom, colors.skyBottom);

    if (day < 1.0f) {
        for (const auto& star : m_stars) {
            float twinkle = 0.65f + 0.35f * sinf(m_time * 1.5f + star.twinkle);
            XMFLOAT4 color = {1.0f, 1.0f, 0.95f, (1.0f - day) * twinkle};
            AddQuad({star.x, star.y + star.size}, {star.x + star.size, star.y},
                    {star.x, star.y - star.size}, {star.x - star.size, star.y}, color);
        }
    }

    // The sun crosses the sky during the day half, the moon half a cycle later
    auto position = [this](float t) {
        return Point{m_aspect * (0.08f + 0.84f * t), 0.45f + 0.4f * sinf(PI * t)};
    };
    float sunTime = (phase - 0.2f) / 0.6f;
    if (sunTime >= 0.0f && sunTime <= 1.0f) {
        Point sun = position(sunTime);
        float alpha = std::min(1.0f, std::min(sunTime, 1.0f - sunTime) * 8.0f);
        AddCircle(sun, 0.095f, {1.0f, 0.92f, 0.62f, 0.35f * alpha}, 40);
        AddCircle(sun, 0.07f, {1.0f, 0.88f, 0.48f, alpha}, 40);
    }
    float moonTime = (fmodf(phase + 0.5f, 1.0f) - 0.2f) / 0.6f;
    if (moonTime >= 0.0f && moonTime <= 1.0f) {
        Point moon = position(moonTime);
        float alpha = std::min(1.0f, std::min(moonTime, 1.0f - moonTime) * 8.0f) * (1.0f - day);
        AddCircle(moon, 0.055f, {0.95f, 0.95f, 1.0f, alpha}, 40);
        AddCircle({moon.x + 0.018f, moon.y + 0.012f}, 0.014f, {0.80f, 0.82f, 0.94f, alpha});
        AddCircle({moon.x - 0.02f, moon.y - 0.016f}, 0.01f, {0.80f, 0.82f, 0.94f, alpha});
    }
}

void LineRacerVis::DrawTerrain(const Colors& colors) {
    const float thickness = 0.01f;
    const float feather = 1.5f / m_height;
    const XMFLOAT4 clear = WithAlpha(colors.edge, 0.0f);

    for (size_t i = 0; i + 1 < m_heights.size(); i++) {
        float x1 = i * SPACING - m_offset;
        float x2 = x1 + SPACING;
        float y1 = m_heights[i];
        float y2 = m_heights[i + 1];
        AddQuad({x1, y1}, {x2, y2}, {x2, 0.0f}, {x1, 0.0f}, colors.ground);
        AddQuad({x1, y1}, {x2, y2}, {x2, y2 - thickness}, {x1, y1 - thickness}, colors.edge);
        AddTriangle({x1, y1 + feather}, {x2, y2 + feather}, {x2, y2}, clear, clear, colors.edge);
        AddTriangle({x1, y1 + feather}, {x2, y2}, {x1, y1}, clear, colors.edge, colors.edge);
    }
}

void LineRacerVis::DrawPuffs() {
    for (const auto& puff : m_puffs) {
        float t = puff.age / puff.life;
        AddCircle({puff.x, puff.y}, puff.size * (0.6f + t), {0.93f, 0.91f, 0.95f, 0.8f * (1.0f - t)}, 12);
    }
}

void LineRacerVis::DrawBuggy(const Colors& colors, float day) {
    // Local coordinates: x forwards, y up from the ground line
    auto place = [this](float x, float y, float angle) {
        return Point{m_x + x * cosf(angle) - y * sinf(angle), m_y + x * sinf(angle) + y * cosf(angle)};
    };

    // Straining lifts the nose and squats the back, while the wheels stay put
    const float pitch = m_angle + m_squat * 0.18f;
    const float rattle = m_squat * 0.0015f * sinf(m_time * 70.0f);
    auto body = [&](float x, float y) { return place(x, y + rattle - m_squat * 0.004f, pitch); };

    // Lighter at night so the tyres and roll bar still show against the dark sky
    const XMFLOAT4 outline = Mix({0.62f, 0.55f, 0.76f, 1.0f}, {0.25f, 0.18f, 0.30f, 1.0f}, day);
    const XMFLOAT4 skin = {1.0f, 0.86f, 0.76f, 1.0f};

    // Driver and roll bar
    AddCircle(body(-0.008f, 0.073f), 0.019f, skin);
    AddCircle(body(0.000f, 0.075f), 0.0032f, outline, 8);
    AddCircle(body(0.002f, 0.067f), 0.004f, {1.0f, 0.55f, 0.65f, 0.8f}, 8);
    AddQuad(body(-0.040f, 0.048f), body(-0.034f, 0.048f), body(-0.028f, 0.100f), body(-0.034f, 0.100f), outline);
    AddQuad(body(-0.034f, 0.100f), body(0.018f, 0.100f), body(0.018f, 0.094f), body(-0.034f, 0.094f), outline);
    AddQuad(body(0.012f, 0.100f), body(0.018f, 0.100f), body(0.032f, 0.048f), body(0.026f, 0.048f), outline);

    // Body
    AddQuad(body(-HALF_LENGTH, 0.028f), body(-HALF_LENGTH + 0.008f, 0.058f), body(0.030f, 0.058f), body(0.030f, 0.028f), colors.body);
    AddQuad(body(0.030f, 0.028f), body(0.030f, 0.058f), body(HALF_LENGTH, 0.044f), body(HALF_LENGTH, 0.028f), colors.body);
    AddQuad(body(-0.058f, 0.046f), body(0.050f, 0.046f), body(0.050f, 0.040f), body(-0.058f, 0.040f), colors.trim);
    AddCircle(body(0.058f, 0.039f), 0.006f, colors.trim, 10);

    for (float x : {-WHEEL_BASE * 0.5f, WHEEL_BASE * 0.5f}) {
        Point hub = place(x, WHEEL_RADIUS, m_angle);
        AddCircle(hub, WHEEL_RADIUS, outline);
        AddCircle(hub, WHEEL_RADIUS * 0.5f, colors.trim, 12);
        float dx = cosf(m_wheelTurn) * WHEEL_RADIUS * 0.5f;
        float dy = sinf(m_wheelTurn) * WHEEL_RADIUS * 0.5f;
        float nx = -dy * 0.25f;
        float ny = dx * 0.25f;
        AddQuad({hub.x - dx + nx, hub.y - dy + ny}, {hub.x + dx + nx, hub.y + dy + ny},
                {hub.x + dx - nx, hub.y + dy - ny}, {hub.x - dx - nx, hub.y - dy - ny}, outline);
    }
}

void LineRacerVis::Draw() {
    float cycles = m_dayTime / DAY_LENGTH;
    float phase = cycles - floorf(cycles);
    float day = std::clamp(0.5f - 1.2f * cosf(2.0f * PI * phase), 0.0f, 1.0f);

    // One palette per day, cross fading into the next one just before midnight
    int index = (int)cycles % NUM_PALETTES;
    const Palette& current = PALETTES[index];
    const Palette& next = PALETTES[(index + 1) % NUM_PALETTES];
    float fade = std::clamp((phase - 0.95f) / 0.05f, 0.0f, 1.0f);

    XMFLOAT4 mixed[6];
    for (int i = 0; i < 6; i++) {
        mixed[i] = Mix(Mix(current.night.c[i], current.day.c[i], day),
                       Mix(next.night.c[i], next.day.c[i], day), fade);
    }
    const Colors colors = {mixed[0], mixed[1], mixed[2], mixed[3], mixed[4], mixed[5]};

    m_vertices.clear();
    if (m_backgroundVisible) {
        // Darken the background image at night
        XMFLOAT4 shade = {0.04f, 0.03f, 0.14f, 0.55f * (1.0f - day)};
        AddQuad({0, 1}, {m_aspect, 1}, {m_aspect, 0}, {0, 0}, shade);
    } else {
        DrawSky(colors, day, phase);
    }
    DrawTerrain(colors);
    DrawPuffs();
    DrawBuggy(colors, day);
}

void LineRacerVis::Update(float deltaTime, const AudioData& audioData, bool useNormalized,
                          ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
                          ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) {
    // Loudness is ranged against its own history, so the engine's normalisation is not needed
    (void)useNormalized;

    // Avoid a physics jump after a stall (window drag, startup)
    Simulate(std::min(deltaTime, 0.1f), audioData);
    Draw();

    D3D11_BUFFER_DESC bufferDesc;
    vertexBuffer->GetDesc(&bufferDesc);
    size_t capacity = bufferDesc.ByteWidth / sizeof(Vertex);
    size_t count = std::min(m_vertices.size(), capacity - capacity % 3);

    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(m_context->Map(vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    memcpy(mapped.pData, m_vertices.data(), count * sizeof(Vertex));
    m_context->Unmap(vertexBuffer, 0);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    m_context->IASetInputLayout(inputLayout);
    m_context->VSSetShader(vertexShader, nullptr, 0);
    m_context->PSSetShader(pixelShader, nullptr, 0);
    m_context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->Draw((UINT)count, 0);
}

void LineRacerVis::HandleInput(WPARAM key) {
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        m_speed = std::max(MIN_SPEED, m_speed - SPEED_STEP);
    } else if (key == VK_OEM_PLUS || key == VK_ADD) {
        m_speed = std::min(MAX_SPEED, m_speed + SPEED_STEP);
    } else if (key == 'R') {
        Respawn();
    } else if (key == VK_SPACE) {
        Jump();
    }
}

std::string LineRacerVis::GetHelpText() const {
    return "-/=: Adjust Scroll Speed\nR: Sky Respawn\nSpace: Jump";
}

void LineRacerVis::ResetToDefaults() {
    m_speed = 100.0f;
}

void LineRacerVis::SaveState(Config& config, int visIndex) {
    (void)visIndex;
    config.lrSpeed = m_speed;
}

void LineRacerVis::LoadState(Config& config, int visIndex) {
    (void)visIndex;
    m_speed = std::clamp(config.lrSpeed, MIN_SPEED, MAX_SPEED);
}
