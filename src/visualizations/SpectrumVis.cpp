#include "SpectrumVis.h"
#include "../Config.h"
#include "../Gradients.h"
#include <algorithm>

namespace {
    // The built in VU meter colours. position is a segment number, 0 (bottom) to 47 (top).
    XMFLOAT4 LedMeterColour(float position) {
        if (position < 12.0f) return {0.0f, 1.0f, 0.0f, 1.0f};                                        // Green
        if (position < 24.0f) return {(position - 12.0f) / 12.0f, 1.0f, 0.0f, 1.0f};                  // To yellow
        if (position < 36.0f) return {1.0f, 1.0f - (position - 24.0f) / 12.0f * 0.5f, 0.0f, 1.0f};    // To orange
        return {1.0f, std::max(0.0f, 0.5f - (position - 36.0f) / 12.0f * 0.5f), 0.0f, 1.0f};          // To red
    }
}

bool SpectrumVis::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) {
    m_device = device;
    m_context = context;
    m_width = width;
    m_height = height;
    return true;
}

void SpectrumVis::Cleanup() {
    // No resources to clean up
}

void SpectrumVis::Update(float deltaTime, const AudioData& audioData,
                         ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
                         ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) {
    std::vector<Vertex> vertices;

    // 28 bars (14 per channel), 48 segments per bar
    const int numBars = 28;
    const int barsPerChannel = numBars / 2;
    const int segmentsPerBar = 48;
    const int rows = segmentsPerBar + 2;     // Room for the gap and the peak above a full bar
    const float barWidth = 2.0f / numBars;  // NDC space -1 to 1
    
    float gap = 0.005f;
    
    const bool useGradient = m_gradients && m_gradient >= 0 && m_gradient < m_gradients->GetCount();
    const Gradient* gradient = useGradient ? &m_gradients->GetGradients()[m_gradient] : nullptr;
    
    for (int i = 0; i < numBars; i++) {
        const int channel = i / barsPerChannel;  // 0 = left
        const int band = i % barsPerChannel;     // 0 = bass
        const float* values = (channel == 0) ? audioData.Left.VolumeAdjusted : audioData.Right.VolumeAdjusted;

        // Each bar shows the highest of its share of the 256 buckets
        float barValue = 0.0f;
        for (int bucket = band * 256 / barsPerChannel; bucket < (band + 1) * 256 / barsPerChannel; bucket++) {
            barValue = std::max(barValue, values[bucket]);
        }
        
        // Scale to 48 segments
        float currentHeightSegments = barValue * segmentsPerBar;
        int numSegments = (int)currentHeightSegments;
        
        // Update Peak
        if (currentHeightSegments > m_peakLevels[i]) {
            m_peakLevels[i] = currentHeightSegments;
        } else {
            m_peakLevels[i] -= m_decayRate * deltaTime;
            if (m_peakLevels[i] < 0.0f) m_peakLevels[i] = 0.0f;
        }

        // Calculate bar position: left channel in the left half, right channel in the right half
        const int column = BassOnLeft(m_layout, channel) ? band : barsPerChannel - 1 - band;
        const float xStart = -1.0f + channel + column * barWidth;
        
        float w = barWidth - 2 * gap;
        float h = 2.0f / rows;
        float segGap = 0.003f;

        // Draw Segments
        const int litSegments = std::min(numSegments, segmentsPerBar);
        const int topSegment = m_stretchToBar ? litSegments - 1 : segmentsPerBar - 1;
        for (int s = 0; s < litSegments; s++) {
            float y = -1.0f + s * h + segGap;
            float segH = h - 2 * segGap;

            // Where this segment falls in the gradient: 0 = bottom, 1 = top of the stretch
            const float t = (topSegment > 0) ? (float)s / topSegment : 0.0f;
            XMFLOAT4 color = gradient ? gradient->Sample(t) : LedMeterColour(t * (segmentsPerBar - 1));
            color.w = 0.35f;  // 65% transparency

            // Main segment (slightly rounded via multiple quads)
            float x = xStart + gap;
            
            // Center quad (main body)
            vertices.push_back({ {x + 0.002f, y + segH - 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w - 0.002f, y + segH - 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            vertices.push_back({ {x + 0.002f, y + 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            
            vertices.push_back({ {x + w - 0.002f, y + segH - 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w - 0.002f, y + 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            vertices.push_back({ {x + 0.002f, y + 0.001f, 0.0f}, color, {-1.0f, -1.0f} });
            
            // Darker border
            XMFLOAT4 borderColor = {color.x * 0.6f, color.y * 0.6f, color.z * 0.6f, color.w};
            float borderThickness = 0.0008f;
            
            // Top border
            vertices.push_back({ {x, y + segH, 0.0f}, borderColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w, y + segH, 0.0f}, borderColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x, y + segH - borderThickness, 0.0f}, borderColor, {-1.0f, -1.0f} });
            
            vertices.push_back({ {x + w, y + segH, 0.0f}, borderColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w, y + segH - borderThickness, 0.0f}, borderColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x, y + segH - borderThickness, 0.0f}, borderColor, {-1.0f, -1.0f} });
        }

        // Draw Peak with 50% transparency, one empty row above the level it marks
        int peakSegment = (int)m_peakLevels[i] + 1;
        if (peakSegment < rows) {
            float y = -1.0f + peakSegment * h + segGap;
            float segH = h - 2 * segGap;
            float x = xStart + gap;
            float w = barWidth - 2 * gap;
            XMFLOAT4 peakColor = (gradient && gradient->hasPeakColor) ? gradient->peakColor
                                                                      : XMFLOAT4{1.0f, 0.0f, 0.0f, 1.0f};
            peakColor.w = 0.5f;  // 50% alpha

            vertices.push_back({ {x, y + segH, 0.0f}, peakColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w, y + segH, 0.0f}, peakColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x, y, 0.0f}, peakColor, {-1.0f, -1.0f} });

            vertices.push_back({ {x + w, y + segH, 0.0f}, peakColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x + w, y, 0.0f}, peakColor, {-1.0f, -1.0f} });
            vertices.push_back({ {x, y, 0.0f}, peakColor, {-1.0f, -1.0f} });
        }
    }

    if (vertices.empty()) return;

    D3D11_MAPPED_SUBRESOURCE ms;
    m_context->Map(vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, vertices.data(), vertices.size() * sizeof(Vertex));
    m_context->Unmap(vertexBuffer, 0);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
    m_context->IASetInputLayout(inputLayout);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(vertexShader, NULL, 0);
    m_context->PSSetShader(pixelShader, NULL, 0);

    m_context->Draw((UINT)vertices.size(), 0);
}

void SpectrumVis::HandleInput(WPARAM key) {
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        m_decayRate = std::max(0.1f, m_decayRate - 0.5f);
    } else if (key == VK_OEM_PLUS || key == VK_ADD) {
        m_decayRate = std::min(20.0f, m_decayRate + 0.5f);
    } else if (key == 'M') {
        m_layout = NextStereoLayout(m_layout);
    } else if (key == 'G') {
        // Cycle: LED meter (-1) -> each gradient in gradients.json -> back to the LED meter
        const int count = m_gradients ? m_gradients->GetCount() : 0;
        m_gradient = (m_gradient + 1 >= count) ? -1 : m_gradient + 1;
    } else if (key == 'S') {
        m_stretchToBar = !m_stretchToBar;
    }
}

std::string SpectrumVis::GetHelpText() const {
    return "-/=: Adjust Decay\n"
           "M: Cycle Stereo Layout\n"
           "G: Cycle Gradient\n"
           "S: Switch Gradient Stretch";
}

void SpectrumVis::ResetToDefaults() {
    m_decayRate = 5.0f;
    m_layout = DEFAULT_STEREO_LAYOUT;
    m_gradient = -1;
    m_stretchToBar = false;
    for (int i = 0; i < 28; i++) {
        m_peakLevels[i] = 0.0f;
    }
}

void SpectrumVis::SaveState(Config& config, int visIndex) {
    config.spectrumDecayRate = m_decayRate;
    config.spectrumStereoLayout = (int)m_layout;
    config.spectrumGradient = m_gradient;
    config.spectrumStretchToBar = m_stretchToBar;
}

void SpectrumVis::LoadState(Config& config, int visIndex) {
    m_decayRate = config.spectrumDecayRate;
    m_layout = ToStereoLayout(config.spectrumStereoLayout);
    m_stretchToBar = config.spectrumStretchToBar;
    // The saved gradient can be gone after gradients.json was edited
    const int count = m_gradients ? m_gradients->GetCount() : 0;
    m_gradient = (config.spectrumGradient >= 0 && config.spectrumGradient < count) ? config.spectrumGradient : -1;
}
