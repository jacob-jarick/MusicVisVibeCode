#include "OutRunVis.h"
#include "../Config.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

using namespace DirectX;

namespace {
    constexpr float TWO_PI = 6.2831853f;
    constexpr float MIN_SPEED = 50.0f;   // 0.5s per line
    constexpr float MAX_SPEED = 250.0f;  // 0.1s per line
    constexpr float SPEED_STEP = 10.0f;
    constexpr int LOG_STEP = 20;         // Percent
    constexpr float MIN_CAM_HEIGHT = 1.0f;  // Lower than this, peaks can pass behind the camera
    constexpr float MAX_CAM_HEIGHT = 3.5f;
    constexpr float CAM_HEIGHT_STEP = 0.1f;
    constexpr int MAX_TILT = 20;         // Degrees
    constexpr int TILT_STEP = 2;

    XMFLOAT4 Mix(const XMFLOAT4& a, const XMFLOAT4& b, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    XMFLOAT4 WithAlpha(XMFLOAT4 color, float alpha) {
        color.w = alpha;
        return color;
    }

    // Repeatable 0-1 value for one point of one row
    float Noise(unsigned serial, int column) {
        unsigned h = serial * 73856093u ^ (unsigned)column * 19349663u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return ((h >> 16) & 0xFFFF) / 65535.0f;
    }
}

bool OutRunVis::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) {
    m_device = device;
    m_context = context;
    m_width = width;
    m_height = height;

    for (auto& row : m_rows) row.fill(0.0f);
    m_live.fill(0.0f);
    m_peak.fill(0.0f);

    // Treble sits next to the road, bass on the outer edge of the hills
    m_columnX[0] = ROAD_HALF;
    for (int i = 1; i <= NUM_BUCKETS; i++) {
        m_columnX[i] = ROAD_HALF + (HILL_OUTER - ROAD_HALF) * i / NUM_BUCKETS;
    }
    for (int i = 1; i <= NUM_OUTER; i++) {
        m_columnX[NUM_BUCKETS + i] = HILL_OUTER * powf(1.3f, (float)i);
    }

    std::mt19937 rng(1984);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    m_stars.resize(330);
    for (auto& star : m_stars) {
        star.x = unit(rng) * 2.0f - 1.0f;
        // Reaches above the screen so there are still stars when looking up
        star.y = HORIZON_Y + 0.08f + unit(rng) * (1.32f - HORIZON_Y);
        star.size = 0.7f + unit(rng) * unit(rng) * 1.6f;
        star.twinkle = unit(rng) * TWO_PI;
    }

    UpdateBuckets();
    UpdateBalanceGains();

    return true;
}

// Bins 1..223 are split into 24 roughly logarithmic buckets. Bin 0 is skipped because the engine
// removes DC before the FFT, so it never carries any sound.
void OutRunVis::UpdateBuckets() {
    const int usableSpan = USABLE_BINS_END - FIRST_BIN;
    int startBin = FIRST_BIN;
    for (int i = 0; i < NUM_BUCKETS; i++) {
        int endBin = FIRST_BIN + (int)(powf((i + 1) / (float)NUM_BUCKETS, 1.8f) * usableSpan + 0.5f);
        endBin = std::max(endBin, startBin + 1);
        m_bucketEdge[i] = startBin;
        m_bucketEdge[i + 1] = endBin;
        m_bucketCentre[i] = sqrtf((float)startBin * (float)(endBin - 1));
        startBin = endBin;
    }
}

// Z modes. Only the ratio between buckets matters for the perceived loudness curve, so the bin
// centres stand in for frequency and the sample rate cancels out.
void OutRunVis::UpdateBalanceGains() {
    const float bassCentre = std::max(m_bucketCentre[0], 1.0f);
    for (int i = 0; i < NUM_BUCKETS; i++) {
        if (m_balance == Balance::None) {
            m_balanceGain[i] = 1.0f;
        } else if (m_balance == Balance::Tilt) {
            m_balanceGain[i] = 1.0f + 0.8f * i / (NUM_BUCKETS - 1);
        } else {
            m_balanceGain[i] = std::clamp(sqrtf(m_bucketCentre[i] / bassCentre), 1.0f, GAIN_CAP);
        }
    }
}

void OutRunVis::Cleanup() {
    // No custom resources to clean up
}

float OutRunVis::GetLineInterval() const {
    return std::clamp(25.0f / m_speed, 0.1f, 0.5f);
}

OutRunVis::Palette OutRunVis::GetPalette() const {
    if (m_dayMode) {
        return {
            {0.4f, 0.2f, 0.6f, 1.0f}, {0.8f, 0.4f, 0.8f, 1.0f},
            {1.0f, 0.5f, 0.3f, 1.0f}, {1.0f, 0.5f, 0.3f, 1.0f}, {1.0f, 0.6f, 0.4f, 0.45f},
            {1.0f, 0.6f, 0.75f, 0.85f}, {0.5f, 0.18f, 0.55f, 1.0f},
            {0.10f, 0.03f, 0.18f, 1.0f}, {0.15f, 0.05f, 0.25f, 1.0f}, {0.42f, 0.10f, 0.45f, 1.0f},
            {1.0f, 1.0f, 0.0f, 1.0f}
        };
    }
    return {
        {0.03f, 0.03f, 0.12f, 1.0f}, {0.2f, 0.1f, 0.4f, 1.0f},
        {0.3f, 0.8f, 1.0f, 1.0f}, {0.6f, 0.2f, 0.85f, 1.0f}, {0.3f, 0.6f, 1.0f, 0.45f},
        {0.3f, 0.55f, 1.0f, 0.75f}, {0.14f, 0.08f, 0.36f, 1.0f},
        {0.01f, 0.01f, 0.06f, 1.0f}, {0.02f, 0.02f, 0.10f, 1.0f}, {0.08f, 0.08f, 0.34f, 1.0f},
        {0.1f, 0.75f, 1.0f, 1.0f}
    };
}

OutRunVis::Row OutRunVis::SampleBuckets(float deltaTime, const AudioData& audioData, bool useNormalized) {
    Row sample{};

    // Loopback capture stops delivering data when nothing plays, leaving the last spectrum behind
    if (audioData.historyIndex != m_lastHistoryIndex) {
        m_lastHistoryIndex = audioData.historyIndex;
        m_staleTime = 0.0f;
    } else {
        m_staleTime += deltaTime;
    }
    if (!audioData.playing || m_staleTime > 0.2f) return sample;

    const float* spectrum = useNormalized ? audioData.SpectrumHighestSample : audioData.Spectrum;

    for (int i = 0; i < NUM_BUCKETS; i++) {
        float highest = 0.0f;
        for (int bin = m_bucketEdge[i]; bin < m_bucketEdge[i + 1]; bin++) {
            highest = std::max(highest, spectrum[bin]);
        }

        // The balancing gain is applied here, before the clamp, so the profile envelope stays the
        // ceiling on how tall a column can get. AudioData itself is never modified.
        sample[i] = std::clamp(highest * m_balanceGain[i], 0.0f, 1.0f);
    }

    return sample;
}

void OutRunVis::AdvanceTerrain(float deltaTime, const Row& sample) {
    float follow = 1.0f - expf(-25.0f * deltaTime);
    for (int i = 0; i < NUM_BUCKETS; i++) {
        m_peak[i] = std::max(m_peak[i], sample[i]);
        m_live[i] += (m_peak[i] - m_live[i]) * follow;
    }

    m_rowPhase += deltaTime / GetLineInterval();
    while (m_rowPhase >= 1.0f) {
        m_rowPhase -= 1.0f;
        // Committed rows never change again; they only travel away from the viewer
        m_newestRow = (m_newestRow + NUM_ROWS - 1) % NUM_ROWS;
        m_rows[m_newestRow] = m_live;
        m_rowSerials[m_newestRow] = m_nextSerial++;
        m_peak = sample;
    }
}

OutRunVis::Profile OutRunVis::BuildProfile(const Row& row, unsigned serial) const {
    Profile profile{};  // Index 0 is the road edge and stays flat

    for (int i = 1; i < SIDE_POINTS; i++) {
        int bucket;
        float envelope = 1.0f;
        if (i <= NUM_BUCKETS) {
            bucket = NUM_BUCKETS - i;
            if (m_balance != Balance::None) {
                float t = (i - 1) / (float)(NUM_BUCKETS - 1);
                envelope = 0.15f + 0.85f * t * t * (3.0f - 2.0f * t);  // Keeps the road valley open
            }
        } else {
            bucket = std::min(3 * (i - NUM_BUCKETS) - 1, NUM_BUCKETS - 1);
        }
        float rock = 0.55f + 0.45f * Noise(serial, i);
        float height = powf(row[bucket], 1.6f) * MAX_HEIGHT * envelope * rock;

        float logHeight = LOG_KNEE * std::log1p(height / LOG_KNEE);
        profile[i] = height + (logHeight - height) * MAX_LOG_BLEND * (m_logPercent / 100.0f);
    }

    return profile;
}

void OutRunVis::UpdateCamera() {
    float tilt = m_camTilt * TWO_PI / 360.0f;
    m_tiltSin = sinf(tilt);
    m_tiltCos = cosf(tilt);
    m_horizonY = HORIZON_Y - tanf(tilt);

    // Distance at which flat ground meets the bottom of the screen
    float k = 1.0f + HORIZON_Y;
    m_nearZ = m_camHeight * (m_tiltCos + k * m_tiltSin) / (k * m_tiltCos - m_tiltSin);

    // A higher camera sees further, so stretch the rows to keep reaching the horizon
    m_farZ = std::max(m_nearZ + NUM_ROWS * ROW_SPACING, m_camHeight * FAR_PER_HEIGHT);
    m_rowSpacing = (m_farZ - m_nearZ) / NUM_ROWS;
}

OutRunVis::Point OutRunVis::Project(float x, float height, float z) const {
    float aspect = m_width / (float)m_height;
    float rise = height - m_camHeight;
    float depth = std::max(z * m_tiltCos + rise * m_tiltSin, 0.05f);
    float up = rise * m_tiltCos - z * m_tiltSin;
    return {x / (depth * aspect), HORIZON_Y + up / depth};
}

void OutRunVis::AddTriangle(Point a, Point b, Point c,
                            const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc) {
    m_vertices.push_back({{a.x, a.y, 0.0f}, ca, {-1.0f, -1.0f}});
    m_vertices.push_back({{b.x, b.y, 0.0f}, cb, {-1.0f, -1.0f}});
    m_vertices.push_back({{c.x, c.y, 0.0f}, cc, {-1.0f, -1.0f}});
}

// Corners go around the quad: a -> b -> c -> d
void OutRunVis::AddQuad(Point a, Point b, Point c, Point d,
                        const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc, const XMFLOAT4& cd) {
    AddTriangle(a, b, c, ca, cb, cc);
    AddTriangle(a, c, d, ca, cc, cd);
}

void OutRunVis::AddBand(float yTop, float yBottom, const XMFLOAT4& top, const XMFLOAT4& bottom) {
    AddQuad({-1.0f, yTop}, {1.0f, yTop}, {1.0f, yBottom}, {-1.0f, yBottom}, top, top, bottom, bottom);
}

// halfWidth is in pixels. Alpha fades to zero at both sides to anti-alias the line.
void OutRunVis::AddLine(Point start, Point end, float halfWidth, const XMFLOAT4& color) {
    float dx = (end.x - start.x) * m_width * 0.5f;
    float dy = (end.y - start.y) * m_height * 0.5f;
    float length = sqrtf(dx * dx + dy * dy);
    if (length < 0.001f) return;

    float reach = halfWidth + 0.7f;
    float nx = -dy / length * reach * 2.0f / m_width;
    float ny = dx / length * reach * 2.0f / m_height;
    XMFLOAT4 edge = WithAlpha(color, 0.0f);

    for (float side : {1.0f, -1.0f}) {
        Point startEdge = {start.x + nx * side, start.y + ny * side};
        Point endEdge = {end.x + nx * side, end.y + ny * side};
        AddQuad(start, end, endEdge, startEdge, color, color, edge, edge);
    }
}

void OutRunVis::RenderSky(const Palette& palette) {
    AddBand(1.0f, m_horizonY, palette.skyTop, palette.skyBottom);
    // Drawn before the sun so it stays crisp against the glow
    AddBand(m_horizonY + 0.22f, m_horizonY, WithAlpha(palette.horizonGlow, 0.0f), palette.horizonGlow);
}

void OutRunVis::RenderStars() {
    for (const auto& star : m_stars) {
        // Slow drift, nearer (bigger) stars move a little faster
        float x = fmodf(star.x + 1.0f + m_time * 0.004f * star.size, 2.0f) - 1.0f;
        float brightness = 0.6f + 0.4f * sinf(m_time * 1.5f + star.twinkle);
        float w = star.size * 2.0f / m_width;
        float h = star.size * 2.0f / m_height;
        XMFLOAT4 color = {1.0f, 1.0f, 1.0f, brightness};
        float y = star.y + (m_horizonY - HORIZON_Y);
        AddQuad({x, y + h}, {x + w, y}, {x, y - h}, {x - w, y},
                color, color, color, color);
    }
}

void OutRunVis::RenderSunMoon(const Palette& palette) {
    const float radius = 0.4f;                      // NDC height units
    const float centerY = m_horizonY + radius * 0.6f;  // Bottom 20% is below the horizon
    const float xScale = m_height / (float)m_width;   // Keeps the orb circular

    const int glowSegments = 64;
    const float glowRadius = radius * 1.8f;
    XMFLOAT4 glowEdge = WithAlpha(palette.orbGlow, 0.0f);
    for (int i = 0; i < glowSegments; i++) {
        float a1 = TWO_PI * i / glowSegments;
        float a2 = TWO_PI * (i + 1) / glowSegments;
        AddTriangle({0.0f, centerY},
                    {cosf(a1) * glowRadius * xScale, centerY + sinf(a1) * glowRadius},
                    {cosf(a2) * glowRadius * xScale, centerY + sinf(a2) * glowRadius},
                    palette.orbGlow, glowEdge, glowEdge);
    }

    // Horizontal slices with gaps between them
    const int numSlices = 8;
    const int stepsPerSlice = 12;
    const float sliceHeight = radius * 2.0f / numSlices;

    auto halfWidth = [&](float y) {
        float dy = y - centerY;
        return sqrtf(std::max(0.0f, radius * radius - dy * dy)) * xScale;
    };
    auto colorAt = [&](float y) {
        return Mix(palette.orbBottom, palette.orbTop, (y - (centerY - radius)) / (radius * 2.0f));
    };

    for (int i = 0; i < numSlices; i++) {
        float bottom = centerY - radius + i * sliceHeight;
        float top = (i == numSlices - 1) ? centerY + radius : bottom + sliceHeight * 0.75f;

        for (int s = 0; s < stepsPerSlice; s++) {
            float y1 = bottom + (top - bottom) * s / stepsPerSlice;
            float y2 = bottom + (top - bottom) * (s + 1) / stepsPerSlice;
            float w1 = halfWidth(y1);
            float w2 = halfWidth(y2);
            AddQuad({-w2, y2}, {w2, y2}, {w1, y1}, {-w1, y1},
                    colorAt(y2), colorAt(y2), colorAt(y1), colorAt(y1));
        }
    }
}

void OutRunVis::RenderGround(const Palette& palette) {
    float farY = Project(0.0f, 0.0f, m_farZ).y;
    AddBand(m_horizonY, farY, palette.haze, palette.haze);
    AddBand(farY, -1.0f, palette.haze, palette.road);

    XMFLOAT4 clear = WithAlpha(palette.horizonGlow, 0.0f);
    AddBand(m_horizonY, m_horizonY - 0.09f, palette.horizonGlow, clear);
    AddLine({-1.0f, m_horizonY}, {1.0f, m_horizonY}, 0.8f, WithAlpha(palette.horizonGlow, 1.0f));
}

// Painter's algorithm: rows are drawn far to near and columns outside in,
// so closer mountains hide whatever is behind them.
void OutRunVis::RenderTerrain(const Palette& palette) {
    const XMFLOAT4 white = {1.0f, 1.0f, 1.0f, 1.0f};
    const float roadX[4] = {-ROAD_HALF, -ROAD_HALF / 3.0f, ROAD_HALF / 3.0f, ROAD_HALF};

    // Mesh rows from the viewer outwards. The first is the live ridge, the rest are committed rows.
    static constexpr int MAX_MESH_ROWS = 1 + NUM_ROWS + NUM_FINE;
    std::array<Profile, MAX_MESH_ROWS> profiles;
    std::array<float, MAX_MESH_ROWS> depth;
    profiles[0] = BuildProfile(m_live, m_nextSerial);
    depth[0] = m_nearZ;
    int meshRows = 1;
    for (int i = 0; i < NUM_ROWS; i++) {
        int index = (m_newestRow + i) % NUM_ROWS;
        Profile profile = BuildProfile(m_rows[index], m_rowSerials[index]);
        float z = m_nearZ + (i + m_rowPhase) * m_rowSpacing;

        if (i < NUM_FINE) {
            const Profile& previous = profiles[meshRows - 1];
            for (int col = 0; col < SIDE_POINTS; col++) {
                profiles[meshRows][col] = (previous[col] + profile[col]) * 0.5f;
            }
            depth[meshRows] = (depth[meshRows - 1] + z) * 0.5f;
            meshRows++;
        }
        profiles[meshRows] = profile;
        depth[meshRows] = z;
        meshRows++;
    }

    auto distance = [this](float z) { return std::clamp((z - m_nearZ) / (m_farZ - m_nearZ), 0.0f, 1.0f); };

    auto fillColor = [&](float height, float t) {
        XMFLOAT4 color = Mix(palette.hillLow, palette.hillHigh, height / (MAX_HEIGHT * 0.6f));
        return Mix(color, palette.haze, t * t);
    };

    // The newest lines glow hotter so the latest beat stands out
    auto lineColor = [&](float t) {
        XMFLOAT4 color = Mix(palette.grid, white, 0.65f * (1.0f - t * NUM_ROWS / 5.0f));
        float fade = std::clamp((1.0f - t) / 0.4f, 0.0f, 1.0f);
        return WithAlpha(color, (1.0f - 0.75f * t) * fade);
    };

    for (int row = meshRows - 2; row >= 0; row--) {
        float zNear = depth[row];
        float zFar = depth[row + 1];
        if (zFar - zNear < 0.0001f) continue;

        const Profile& nearRow = profiles[row];
        const Profile& farRow = profiles[row + 1];
        float tNear = distance(zNear);
        float tFar = distance(zFar);
        XMFLOAT4 line = lineColor(tFar);
        float lineWidth = 1.2f - 0.9f * tFar;

        for (float side : {-1.0f, 1.0f}) {
            for (int col = SIDE_POINTS - 2; col >= 0; col--) {
                float xIn = m_columnX[col] * side;
                float xOut = m_columnX[col + 1] * side;
                Point nearIn = Project(xIn, nearRow[col], zNear);
                Point farIn = Project(xIn, farRow[col], zFar);
                Point nearOut = Project(xOut, nearRow[col + 1], zNear);
                Point farOut = Project(xOut, farRow[col + 1], zFar);
                // With tilt, x depends on height, so check every corner before skipping
                if (std::min({fabsf(nearIn.x), fabsf(farIn.x), fabsf(nearOut.x), fabsf(farOut.x)}) > 1.0f) continue;

                AddQuad(nearIn, nearOut, farOut, farIn,
                        fillColor(nearRow[col], tNear), fillColor(nearRow[col + 1], tNear),
                        fillColor(farRow[col + 1], tFar), fillColor(farRow[col], tFar));
                AddLine(farIn, farOut, lineWidth, line);
                AddLine(nearOut, farOut, lineWidth, line);
            }
        }

        XMFLOAT4 roadNear = Mix(palette.road, palette.haze, tNear * tNear);
        XMFLOAT4 roadFar = Mix(palette.road, palette.haze, tFar * tFar);
        AddQuad(Project(-ROAD_HALF, 0.0f, zNear), Project(ROAD_HALF, 0.0f, zNear),
                Project(ROAD_HALF, 0.0f, zFar), Project(-ROAD_HALF, 0.0f, zFar),
                roadNear, roadNear, roadFar, roadFar);
        AddLine(Project(-ROAD_HALF, 0.0f, zFar), Project(ROAD_HALF, 0.0f, zFar), lineWidth, line);
        for (int i = 0; i < 4; i++) {
            float width = (i == 0 || i == 3) ? lineWidth * 2.0f : lineWidth;
            AddLine(Project(roadX[i], 0.0f, zNear), Project(roadX[i], 0.0f, zFar), width, line);
        }
    }

    // Front face of the mesh: solid below the live ridge, then the ridge itself
    XMFLOAT4 front = lineColor(0.0f);
    for (float side : {-1.0f, 1.0f}) {
        for (int col = SIDE_POINTS - 2; col >= 0; col--) {
            Point in = Project(m_columnX[col] * side, profiles[0][col], m_nearZ);
            Point out = Project(m_columnX[col + 1] * side, profiles[0][col + 1], m_nearZ);
            if (fabsf(in.x) > 1.0f && fabsf(out.x) > 1.0f) continue;

            AddQuad(in, out, {out.x, -1.0f}, {in.x, -1.0f},
                    fillColor(profiles[0][col], 0.0f), fillColor(profiles[0][col + 1], 0.0f),
                    palette.hillLow, palette.hillLow);
            AddLine(in, out, 2.2f, front);
        }
    }
}

void OutRunVis::Update(float deltaTime, const AudioData& audioData, bool useNormalized,
                       ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
                       ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) {
    // Avoid a burst of identical rows after a stall (window drag, startup)
    deltaTime = std::min(deltaTime, 0.1f);
    m_time += deltaTime;
    AdvanceTerrain(deltaTime, SampleBuckets(deltaTime, audioData, useNormalized));
    UpdateCamera();

    Palette palette = GetPalette();
    m_vertices.clear();
    RenderSky(palette);
    if (!m_dayMode) RenderStars();
    RenderSunMoon(palette);
    RenderGround(palette);
    RenderTerrain(palette);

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

void OutRunVis::HandleInput(WPARAM key) {
    if (key == 'V') {
        m_dayMode = !m_dayMode;
    } else if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        m_speed = std::max(MIN_SPEED, m_speed - SPEED_STEP);
    } else if (key == VK_OEM_PLUS || key == VK_ADD) {
        m_speed = std::min(MAX_SPEED, m_speed + SPEED_STEP);
    } else if (key == 'S') {
        m_logPercent = (m_logPercent + LOG_STEP) % (100 + LOG_STEP);  // 100 wraps to 0
    } else if (key == VK_UP || key == VK_DOWN) {
        float height = m_camHeight + (key == VK_UP ? CAM_HEIGHT_STEP : -CAM_HEIGHT_STEP);
        height = std::round(height * 10.0f) / 10.0f;  // Stops float drift over repeated presses
        m_camHeight = std::clamp(height, MIN_CAM_HEIGHT, MAX_CAM_HEIGHT);
    } else if (key == 'Q') {
        m_camTilt = std::min(MAX_TILT, m_camTilt + TILT_STEP);
    } else if (key == 'A') {
        m_camTilt = std::max(-MAX_TILT, m_camTilt - TILT_STEP);
    } else if (key == 'Z') {
        // Cycle spectrum balancing: None -> Tilt -> Perceived Loudness -> None
        if (m_balance == Balance::None) {
            m_balance = Balance::Tilt;
        } else if (m_balance == Balance::Tilt) {
            m_balance = Balance::PerceivedLoudness;
        } else {
            m_balance = Balance::None;
        }
        UpdateBalanceGains();
    }
}

std::string OutRunVis::GetHelpText() const {
    return "V: Toggle Day/Night\n-/=: Adjust Scroll Speed\nS: Cycle Log Scaling\n"
           "Up/Down: Camera Height\nQ/A: Look Up/Down\nZ: Cycle Spectrum Balance";
}

void OutRunVis::ResetToDefaults() {
    m_speed = 100.0f;
    m_dayMode = true;
    m_logPercent = 100;
    m_camHeight = DEFAULT_CAM_HEIGHT;
    m_camTilt = 0;
    m_balance = Balance::Tilt;
    UpdateBalanceGains();
}

void OutRunVis::SaveState(Config& config, int visIndex) {
    config.orSpeed = m_speed;
    config.orDayMode = m_dayMode;
    config.orLogPercent = m_logPercent;
    config.orCamHeight = m_camHeight;
    config.orCamTilt = m_camTilt;
    config.orSpectrumBalance = (int)m_balance;
}

void OutRunVis::LoadState(Config& config, int visIndex) {
    m_speed = std::clamp(config.orSpeed, MIN_SPEED, MAX_SPEED);
    m_dayMode = config.orDayMode;
    // Snap hand-edited values to a step
    m_logPercent = std::clamp(config.orLogPercent, 0, 100) / LOG_STEP * LOG_STEP;
    m_camHeight = std::clamp(config.orCamHeight, MIN_CAM_HEIGHT, MAX_CAM_HEIGHT);
    m_camTilt = std::clamp(config.orCamTilt, -MAX_TILT, MAX_TILT);
    m_balance = (Balance)std::clamp(config.orSpectrumBalance, 0, 2);
    UpdateBalanceGains();
}
