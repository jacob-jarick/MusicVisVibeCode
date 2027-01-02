#include "Spectrum2Vis.h"
#include "../Config.h"
#include <algorithm>

bool Spectrum2Vis::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) {
    m_device = device;
    m_context = context;
    m_width = width;
    m_height = height;
    return true;
}

void Spectrum2Vis::Cleanup() {
    // No resources to clean up for Spectrum2
}

void Spectrum2Vis::Update(float deltaTime, const AudioData& audioData, bool useNormalized,
                         ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
                         ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) {
    std::vector<Vertex> vertices;

    // 28 bars (14 per channel), 48 segments per bar
    const int numBars = 28;
    const int barsPerChannel = numBars / 2;
    const int segmentsPerBar = 48;
    const float barWidth = 2.0f / numBars;  // NDC space -1 to 1
    
    float gap = 0.005f;
    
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
        float h = 2.0f / segmentsPerBar;
        float segGap = 0.003f;

        // Draw Segments
        for (int s = 0; s < numSegments && s < segmentsPerBar; s++) {
            float y = -1.0f + s * h + segGap;
            float segH = h - 2 * segGap;

            // Smooth color gradient with 65% transparency (alpha = 0.35)
            XMFLOAT4 color;
            if (s < 12) {
                // Green zone (0-12)
                color = {0.0f, 1.0f, 0.0f, 0.35f};
            } else if (s < 24) {
                // Green to Yellow gradient (12-24)
                float t = (float)(s - 12) / 12.0f;
                color = {t, 1.0f, 0.0f, 0.35f};
            } else if (s < 36) {
                // Yellow to Orange gradient (24-36)
                float t = (float)(s - 24) / 12.0f;
                color = {1.0f, 1.0f - t * 0.5f, 0.0f, 0.35f};
            } else {
                // Orange to Red gradient (36-48)
                float t = (float)(s - 36) / 12.0f;
                color = {1.0f, 0.5f - t * 0.5f, 0.0f, 0.35f};
            }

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

        // Draw Peak with 50% transparency
        int peakSegment = (int)m_peakLevels[i];
        if (peakSegment >= 0 && peakSegment < segmentsPerBar + 1) {
            float y = -1.0f + peakSegment * h + segGap;
            float segH = h - 2 * segGap;
            float x = xStart + gap;
            float w = barWidth - 2 * gap;
            XMFLOAT4 peakColor = {1.0f, 0.0f, 0.0f, 0.5f}; // Red peak, 50% alpha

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

void Spectrum2Vis::HandleInput(WPARAM key) {
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        m_decayRate = std::max(0.1f, m_decayRate - 0.5f);
    } else if (key == VK_OEM_PLUS || key == VK_ADD) {
        m_decayRate = std::min(20.0f, m_decayRate + 0.5f);
    } else if (key == 'M') {
        m_layout = NextStereoLayout(m_layout);
    }
}

std::string Spectrum2Vis::GetHelpText() const {
    return "-/=: Adjust Decay\n"
           "M: Cycle Stereo Layout";
}

void Spectrum2Vis::ResetToDefaults() {
    m_decayRate = 5.0f;
    m_layout = DEFAULT_STEREO_LAYOUT;
    for (int i = 0; i < 28; i++) {
        m_peakLevels[i] = 0.0f;
    }
}

void Spectrum2Vis::SaveState(Config& config, int visIndex) {
    config.s2DecayRate = m_decayRate;
    config.s2StereoLayout = (int)m_layout;
}

void Spectrum2Vis::LoadState(Config& config, int visIndex) {
    m_decayRate = config.s2DecayRate;
    m_layout = ToStereoLayout(config.s2StereoLayout);
}
