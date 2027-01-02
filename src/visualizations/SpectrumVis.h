#pragma once
#include "BaseVisualization.h"
#include "StereoLayout.h"

class SpectrumVis : public BaseVisualization {
public:
    SpectrumVis() = default;
    ~SpectrumVis() override { Cleanup(); }
    
    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) override;
    void Cleanup() override;
    void Update(float deltaTime, const AudioData& audioData,
               ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
               ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) override;
    void HandleInput(WPARAM key) override;
    std::string GetHelpText() const override;
    void ResetToDefaults() override;
    void SaveState(class Config& config, int visIndex) override;
    void LoadState(class Config& config, int visIndex) override;
    void SetGradientLibrary(const GradientLibrary* gradients) override { m_gradients = gradients; }

private:
    float m_peakLevels[28] = {0};   // Left channel's 14 bars, then the right's, bass first
    float m_decayRate = 5.0f;       // Segments per second (default: 1 segment every 0.2s)
    StereoLayout m_layout = DEFAULT_STEREO_LAYOUT;
    int m_gradient = -1;            // -1 = built in LED meter, 0..N-1 = index into gradients.json
    bool m_stretchToBar = false;    // Gradient covers each bar's lit segments instead of the full height
    const GradientLibrary* m_gradients = nullptr;
};
