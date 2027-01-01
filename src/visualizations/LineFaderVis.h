#pragma once
#include "BaseVisualization.h"
#include <deque>
#include <vector>

class LineFaderVis : public BaseVisualization {
public:
    LineFaderVis() = default;
    ~LineFaderVis() override { Cleanup(); }
    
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
    void SetGradientLibrary(const GradientLibrary* gradients) override;

private:
    enum class MirrorMode { None, BassEdges, BassCenter };
    enum class GradientStyle { AcrossLine, SolidColourCycle };

    static constexpr int kBins = 224;             // Bins 0-223 are drawn (top 32 dropped)
    static constexpr int kLastBin = 223;          // Index of the last drawn bin
    static constexpr int kMaxLines = 50;          // Trail size: 2% per line = 50 visible lines
    static constexpr float kGradientCycleSeconds = 5.0f;
    static constexpr float kMinFadeStep = 0.02f;  // 2% per line, 50 lines
    static constexpr float kMaxFadeStep = 0.25f;  // 25% per line, 4 lines
    static constexpr float kFadeStepSize = 0.01f; // ',' / '.' step

    // One line of the trail
    struct Line {
        float y[kBins];  // Smoothed spectrum values
        float phase;     // Gradient position when the line was drawn (0-1)
    };

    int m_scrollSpeed = 5;            // Pixels a line moves up per frame (1-50)
    float m_fadeStep = 0.10f;         // Extra transparency per line (0.02-0.25): 0.10 = 10 lines
    MirrorMode m_mirrorMode = MirrorMode::BassEdges;
    int m_gradient = -1;              // -1 = Plain White (no gradient), 0..N-1 = index into gradients.json
    GradientStyle m_gradientStyle = GradientStyle::AcrossLine;
    float m_phase = 0.0f;             // Gradient cycle position (0-1), used by Solid Colour Cycle
    const GradientLibrary* m_gradients = nullptr;
    std::deque<Line> m_lines;         // Trail: newest line first, oldest last
    std::vector<Vertex> m_vertices;   // Vertex scratch buffer, reused every frame
};
