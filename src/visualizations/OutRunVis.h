#pragma once
#include "BaseVisualization.h"
#include <array>
#include <vector>

class OutRunVis : public BaseVisualization {
public:
    OutRunVis() = default;
    ~OutRunVis() override { Cleanup(); }

    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) override;
    void Cleanup() override;
    void Update(float deltaTime, const AudioData& audioData, bool useNormalized,
               ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
               ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) override;
    void HandleInput(WPARAM key) override;
    std::string GetHelpText() const override;
    void ResetToDefaults() override;
    void SaveState(class Config& config, int visIndex) override;
    void LoadState(class Config& config, int visIndex) override;

private:
    static constexpr int NUM_BUCKETS = 24;
    static constexpr int NUM_ROWS = 44;       // Committed ridge lines between viewer and horizon
    static constexpr int NUM_FINE = 20;       // Nearest rows get an extra grid line in between
    static constexpr int NUM_OUTER = 11;      // Extra scenery columns beyond the bass edge
    static constexpr int SIDE_POINTS = 1 + NUM_BUCKETS + NUM_OUTER;  // Road edge + hills + scenery

    // Spectrum bins. Bin 0 is DC: the engine removes DC before the FFT, so it is always ~0 and is discarded.
    static constexpr int FIRST_BIN = 1;
    static constexpr int USABLE_BINS_END = 224;  // Bins 1..223; 224..255 are the trimmed treble end
    static constexpr float GAIN_CAP = 8.0f;      // +18 dB, top of the perceived loudness curve

    enum class Balance { None, Tilt, PerceivedLoudness };  // Z: which frequencies the hills favour

    // World units. The camera sits at x=0, m_camHeight above the ground, looking along +z.
    static constexpr float HORIZON_Y = 0.1f;  // Screen position (NDC) of the horizon with no tilt
    static constexpr float DEFAULT_CAM_HEIGHT = 1.5f;
    static constexpr float ROW_SPACING = 0.24f;    // Minimum depth between rows
    static constexpr float FAR_PER_HEIGHT = 7.9f;  // Minimum draw distance per unit of camera height
    static constexpr float ROAD_HALF = 0.45f;
    static constexpr float HILL_OUTER = 2.3f;
    static constexpr float MAX_HEIGHT = 1.9f;  // Before compression
    static constexpr float MAX_LOG_BLEND = 0.5f;  // Mix at 100%: 0 = linear, 1 = logarithmic
    static constexpr float LOG_KNEE = 0.5f;       // Heights well above this get squashed the most

    using Row = std::array<float, NUM_BUCKETS>;      // Bucket 0 = bass
    using Profile = std::array<float, SIDE_POINTS>;  // Heights from road edge outwards

    struct Point { float x, y; };

    struct Palette {
        XMFLOAT4 skyTop, skyBottom;
        XMFLOAT4 orbTop, orbBottom, orbGlow;
        XMFLOAT4 horizonGlow, haze;
        XMFLOAT4 road, hillLow, hillHigh;
        XMFLOAT4 grid;
    };

    struct Star {
        float x, y;
        float size;
        float twinkle;
    };

    float m_speed = 100.0f;
    bool m_dayMode = true;
    int m_logPercent = 100;  // Strength of the height compression
    Balance m_balance = Balance::Tilt;
    float m_time = 0.0f;

    float m_camHeight = DEFAULT_CAM_HEIGHT;
    int m_camTilt = 0;  // Degrees, positive looks up

    // Derived from the camera every frame
    float m_tiltSin = 0.0f;
    float m_tiltCos = 1.0f;
    float m_horizonY = HORIZON_Y;
    float m_nearZ = 1.0f;  // Depth of the newest ridge
    float m_farZ = 1.0f;
    float m_rowSpacing = ROW_SPACING;

    // Terrain: m_rows is a ring buffer, m_newestRow is the row closest to the viewer
    std::array<Row, NUM_ROWS> m_rows{};
    std::array<unsigned, NUM_ROWS> m_rowSerials{};  // Seeds each row's rocky detail
    unsigned m_nextSerial = 0;
    int m_newestRow = 0;
    Row m_live{};            // Front ridge, follows the music until it is committed
    Row m_peak{};            // Loudest value per bucket in the current sampling window
    float m_rowPhase = 0.0f; // 0-1 progress towards the next committed row

    int m_lastHistoryIndex = -1;
    float m_staleTime = 0.0f;

    std::array<float, SIDE_POINTS> m_columnX{};
    std::vector<Star> m_stars;
    std::vector<Vertex> m_vertices;

    std::array<int, NUM_BUCKETS + 1> m_bucketEdge{};   // Bucket i spans bins [edge[i], edge[i + 1])
    std::array<float, NUM_BUCKETS> m_bucketCentre{};   // Centre bin of each bucket, a frequency proxy
    std::array<float, NUM_BUCKETS> m_balanceGain{};    // Per-bucket gain for the current balancing mode

    void UpdateBuckets();
    void UpdateBalanceGains();

    float GetLineInterval() const;
    Palette GetPalette() const;
    Row SampleBuckets(float deltaTime, const AudioData& audioData, bool useNormalized);
    void AdvanceTerrain(float deltaTime, const Row& sample);
    Profile BuildProfile(const Row& row, unsigned serial) const;
    void UpdateCamera();
    Point Project(float x, float height, float z) const;

    void RenderSky(const Palette& palette);
    void RenderStars();
    void RenderSunMoon(const Palette& palette);
    void RenderGround(const Palette& palette);
    void RenderTerrain(const Palette& palette);

    void AddTriangle(Point a, Point b, Point c, const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc);
    void AddQuad(Point a, Point b, Point c, Point d,
                 const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc, const XMFLOAT4& cd);
    void AddBand(float yTop, float yBottom, const XMFLOAT4& top, const XMFLOAT4& bottom);
    void AddLine(Point start, Point end, float halfWidth, const XMFLOAT4& color);
};
