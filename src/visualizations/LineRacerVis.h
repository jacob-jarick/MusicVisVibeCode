#pragma once
#include "BaseVisualization.h"
#include <array>
#include <deque>
#include <vector>

// Distances are in screen heights (1.0 = window height, y = 0 at the bottom, x = 0 at the left)
class LineRacerVis : public BaseVisualization {
public:
    LineRacerVis() = default;
    ~LineRacerVis() override { Cleanup(); }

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
    void SetBackgroundVisible(bool visible) override { m_backgroundVisible = visible; }

private:
    static constexpr int WINDOW_SAMPLES = 100;  // 10 seconds of loudness, one sample per 0.1s

    struct Point { float x, y; };

    struct Colors {
        XMFLOAT4 skyTop, skyBottom, ground, edge, body, trim;
    };

    struct Puff {
        float x, y;
        float vx, vy;
        float age, life;
        float size;
    };

    struct Star { float x, y, size, twinkle; };

    float m_speed = 100.0f;  // Percent
    bool m_backgroundVisible = false;
    float m_time = 0.0f;
    float m_dayTime = 0.0f;
    float m_aspect = 16.0f / 9.0f;

    // Loudness
    std::array<float, 256> m_weights{};  // A-weighting per bin, as a power gain
    std::array<float, WINDOW_SAMPLES> m_window{};
    int m_windowCount = 0;
    int m_windowNext = 0;
    float m_windowTimer = 0.0f;
    float m_loudness = 0.0f;  // dB
    int m_lastHistoryIndex = -1;
    float m_staleTime = 1.0f;
    float m_targetHeight = 0.0f;
    float m_smoothedHeight = 0.0f;

    // Terrain: point i sits at x = i * spacing - m_offset
    std::deque<float> m_heights;
    float m_offset = 0.0f;

    // Buggy. (m_x, m_y) is the point between the wheels, on the ground line
    float m_x = 0.0f;
    float m_y = 0.0f;
    float m_vx = 0.0f;  // Velocity relative to the terrain
    float m_vy = 0.0f;
    float m_angle = 0.0f;
    float m_spin = 0.0f;
    float m_squat = 0.0f;  // 0-1, how hard the engine is straining
    float m_wheelTurn = 0.0f;
    float m_smokeTimer = 0.0f;
    float m_accumulator = 0.0f;
    bool m_grounded = false;
    bool m_fromSky = true;  // A drop from the sky can never crash
    bool m_straining = false;

    std::vector<Puff> m_puffs;
    std::vector<Star> m_stars;
    std::vector<Vertex> m_vertices;

    float GetScrollSpeed() const;
    void Simulate(float deltaTime, const AudioData& audioData);
    void SampleLoudness(float deltaTime, const AudioData& audioData);
    void Step(float step);
    void StepTerrain(float step);
    void StepBuggy(float step);
    float HeightAt(float x) const;
    float SlopeAt(float x, float reach) const;
    bool ArcLeavesGround() const;
    void Jump();
    void Respawn();
    void AddPuff(float x, float y, float vx, float vy, float size, float life);

    void Draw();
    void DrawSky(const Colors& colors, float day, float phase);
    void DrawTerrain(const Colors& colors);
    void DrawBuggy(const Colors& colors, float day);
    void DrawPuffs();
    void AddTriangle(Point a, Point b, Point c, const XMFLOAT4& ca, const XMFLOAT4& cb, const XMFLOAT4& cc);
    void AddQuad(Point a, Point b, Point c, Point d, const XMFLOAT4& color);
    void AddCircle(Point centre, float radius, const XMFLOAT4& color, int segments = 20);
};
