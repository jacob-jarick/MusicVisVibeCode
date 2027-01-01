#include "LineFaderVis.h"
#include "../Config.h"
#include "../Gradients.h"
#include <algorithm>
#include <cmath>

namespace {
float BinValue(const AudioData& audioData, bool useNormalized, int bin) {
    if (bin < 0) bin = 0;
    if (bin > 255) bin = 255;
    return useNormalized ? audioData.SpectrumNormalized[bin] : audioData.Spectrum[bin];
}
}  // namespace

bool LineFaderVis::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height) {
    m_device = device;
    m_context = context;
    m_width = width;
    m_height = height;
    m_lines.clear();
    return true;
}

void LineFaderVis::Cleanup() {
    m_lines.clear();
}

void LineFaderVis::Update(float deltaTime, const AudioData& audioData, bool useNormalized,
                          ID3D11Buffer* vertexBuffer, ID3D11InputLayout* inputLayout,
                          ID3D11VertexShader* vertexShader, ID3D11PixelShader* pixelShader) {
    // Advance the gradient cycle: one full rotation takes kGradientCycleSeconds
    m_phase += deltaTime / kGradientCycleSeconds;
    m_phase -= floorf(m_phase);

    // Smoothed spectrum (rolling average of 3) for the new line at the bottom of the screen
    Line newLine;
    newLine.phase = m_phase;
    for (int i = 0; i < kBins; i++) {
        float val = BinValue(audioData, useNormalized, i);
        float prev = (i > 0) ? BinValue(audioData, useNormalized, i - 1) : val;
        float next = BinValue(audioData, useNormalized, i + 1);
        newLine.y[i] = (prev + val + next) / 3.0f;
    }
    m_lines.push_front(newLine);
    while ((int)m_lines.size() > kMaxLines) {
        m_lines.pop_back();
    }

    std::vector<Vertex>& vertices = m_vertices;
    vertices.clear();
    D3D11_MAPPED_SUBRESOURCE ms;
    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    XMFLOAT4 white = { 1.0f, 1.0f, 1.0f, 1.0f };

    const bool useGradient = m_gradients && m_gradient >= 0 && m_gradient < m_gradients->GetCount();
    const Gradient* gradient = useGradient ? &m_gradients->GetGradients()[m_gradient] : nullptr;

    // Line k (0 = newest) sits k * scrollSpeed pixels above the bottom of the screen
    const float baseY = -1.0f;
    const float scaleHeight = 0.8f;  // Use 80% of screen height for spectrum
    const float scrollNDC = (float)m_scrollSpeed * 2.0f / (float)m_height;

    // Helper lambda to draw a line segment: darker outer stroke plus a brighter core
    auto DrawLineSegment = [&](float x1, float y1, float x2, float y2,
                               const XMFLOAT4& core1, const XMFLOAT4& edge1,
                               const XMFLOAT4& core2, const XMFLOAT4& edge2) {
        float outerThickness = 0.004f;  // Outer stroke thickness
        float innerThickness = 0.002f;  // Inner core thickness

        // Calculate perpendicular offset for line thickness
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = sqrtf(dx * dx + dy * dy);
        if (len < 0.0001f) return;

        float perpX = -dy / len;
        float perpY = dx / len;

        // Draw outer stroke
        vertices.push_back({ {x1 + perpX * outerThickness, y1 + perpY * outerThickness, 0.0f}, edge1, {-1.0f, -1.0f} });
        vertices.push_back({ {x2 + perpX * outerThickness, y2 + perpY * outerThickness, 0.0f}, edge2, {-1.0f, -1.0f} });
        vertices.push_back({ {x1 - perpX * outerThickness, y1 - perpY * outerThickness, 0.0f}, edge1, {-1.0f, -1.0f} });

        vertices.push_back({ {x2 + perpX * outerThickness, y2 + perpY * outerThickness, 0.0f}, edge2, {-1.0f, -1.0f} });
        vertices.push_back({ {x2 - perpX * outerThickness, y2 - perpY * outerThickness, 0.0f}, edge2, {-1.0f, -1.0f} });
        vertices.push_back({ {x1 - perpX * outerThickness, y1 - perpY * outerThickness, 0.0f}, edge1, {-1.0f, -1.0f} });

        // Draw inner core
        vertices.push_back({ {x1 + perpX * innerThickness, y1 + perpY * innerThickness, 0.0f}, core1, {-1.0f, -1.0f} });
        vertices.push_back({ {x2 + perpX * innerThickness, y2 + perpY * innerThickness, 0.0f}, core2, {-1.0f, -1.0f} });
        vertices.push_back({ {x1 - perpX * innerThickness, y1 - perpY * innerThickness, 0.0f}, core1, {-1.0f, -1.0f} });

        vertices.push_back({ {x2 + perpX * innerThickness, y2 + perpY * innerThickness, 0.0f}, core2, {-1.0f, -1.0f} });
        vertices.push_back({ {x2 - perpX * innerThickness, y2 - perpY * innerThickness, 0.0f}, core2, {-1.0f, -1.0f} });
        vertices.push_back({ {x1 - perpX * innerThickness, y1 - perpY * innerThickness, 0.0f}, core1, {-1.0f, -1.0f} });
    };

    // Draws one whole line: colours come from the gradient, opacity from the line's age.
    //  Across Line        - the gradient runs along the line, bass at t = 0
    //  Solid Colour Cycle - the whole line is one colour, taken when the line was drawn
    auto DrawLine = [&](const Line& line, float yOffset, float alpha) {
        auto LineColors = [&](int bin, XMFLOAT4& core, XMFLOAT4& edge) {
            if (gradient) {
                core = (m_gradientStyle == GradientStyle::SolidColourCycle)
                     ? gradient->Sample(line.phase)
                     : gradient->Sample((float)bin / (float)kLastBin);
                edge = { core.x * 0.55f, core.y * 0.55f, core.z * 0.55f, 1.0f };
            } else {
                core = white;  // Plain White - solid white line, no separate outline colour
                edge = white;
            }
            core.w = alpha;
            edge.w = alpha;
        };

        // Draw one smoothed spectrum segment. t follows the bin index, so bass is at t = 0 and
        // both halves of a mirrored line get the same colours.
        auto DrawSegment = [&](int i, float x1, float x2) {
            float y1 = baseY + yOffset + line.y[i] * scaleHeight;
            float y2 = baseY + yOffset + line.y[i + 1] * scaleHeight;
            XMFLOAT4 core1, edge1, core2, edge2;
            LineColors(i, core1, edge1);
            LineColors(i + 1, core2, edge2);
            DrawLineSegment(x1, y1, x2, y2, core1, edge1, core2, edge2);
        };

        if (m_mirrorMode == MirrorMode::None) {
            // No mirror - full spectrum across screen (using first 224 bins, dropping high end)
            for (int i = 0; i < kLastBin; i++) {
                DrawSegment(i, -1.0f + (float)i / (float)kLastBin * 2.0f, -1.0f + (float)(i + 1) / (float)kLastBin * 2.0f);
            }
        } else if (m_mirrorMode == MirrorMode::BassEdges) {
            // Bass at edges - mirror at center
            for (int i = 0; i < kLastBin; i++) {  // Left half: normal spectrum
                DrawSegment(i, -1.0f + (float)i / (float)kLastBin, -1.0f + (float)(i + 1) / (float)kLastBin);
            }
            for (int i = 0; i < kLastBin; i++) {  // Right half: flipped spectrum
                DrawSegment(i, 1.0f - (float)i / (float)kLastBin, 1.0f - (float)(i + 1) / (float)kLastBin);
            }
        } else {  // BassCenter
            // Bass in center - mirror at edges
            for (int i = 0; i < kLastBin; i++) {  // Left half: flipped spectrum
                DrawSegment(i, 0.0f - (float)i / (float)kLastBin, 0.0f - (float)(i + 1) / (float)kLastBin);
            }
            for (int i = 0; i < kLastBin; i++) {  // Right half: normal spectrum
                DrawSegment(i, 0.0f + (float)i / (float)kLastBin, 0.0f + (float)(i + 1) / (float)kLastBin);
            }
        }
    };

    // Draw the trail oldest first so the newest line ends up on top.
    // Line k is 1 - fadeStep * k opaque: 10% steps give 10 lines, the oldest at 10% opacity.
    for (int k = (int)m_lines.size() - 1; k >= 0; k--) {
        float alpha = 1.0f - m_fadeStep * (float)k;
        if (alpha <= 0.0f) continue;           // fully faded
        float yOffset = (float)k * scrollNDC;
        if (baseY + yOffset >= 1.0f) continue; // above the top of the screen
        DrawLine(m_lines[k], yOffset, alpha);
    }

    if (!vertices.empty()) {
        m_context->Map(vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
        memcpy(ms.pData, vertices.data(), vertices.size() * sizeof(Vertex));
        m_context->Unmap(vertexBuffer, 0);

        m_context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
        m_context->IASetInputLayout(inputLayout);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->VSSetShader(vertexShader, NULL, 0);
        m_context->PSSetShader(pixelShader, NULL, 0);
        m_context->Draw((UINT)vertices.size(), 0);
    }
}

void LineFaderVis::HandleInput(WPARAM key) {
    if (key == VK_OEM_COMMA) {  // ',' Key
        m_fadeStep = std::max(kMinFadeStep, m_fadeStep - kFadeStepSize);  // Less fade per line, longer trail
    } else if (key == VK_OEM_PERIOD) {  // '.' Key
        m_fadeStep = std::min(kMaxFadeStep, m_fadeStep + kFadeStepSize);  // More fade per line, shorter trail
    } else if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        m_scrollSpeed = std::max(1, m_scrollSpeed - 1);  // Minimum 1 pixel
    } else if (key == VK_OEM_PLUS || key == VK_ADD) {
        m_scrollSpeed = std::min(50, m_scrollSpeed + 1);  // Maximum 50 pixels
    } else if (key == 'M') {
        // Cycle through mirror modes
        if (m_mirrorMode == MirrorMode::None) {
            m_mirrorMode = MirrorMode::BassEdges;
        } else if (m_mirrorMode == MirrorMode::BassEdges) {
            m_mirrorMode = MirrorMode::BassCenter;
        } else {
            m_mirrorMode = MirrorMode::None;
        }
    } else if (key == 'G') {
        // Cycle: Plain White (-1) -> each gradient in gradients.json -> back to Plain White
        int count = m_gradients ? m_gradients->GetCount() : 0;
        if (count > 0) {
            if (m_gradient < -1) m_gradient = -1;
            m_gradient++;
            if (m_gradient >= count) m_gradient = -1;
        }
    } else if (key == 'S') {
        // Cycle gradient style: Across Line -> Solid Colour Cycle -> repeat
        m_gradientStyle = (m_gradientStyle == GradientStyle::AcrossLine)
                        ? GradientStyle::SolidColourCycle
                        : GradientStyle::AcrossLine;
    }
}

std::string LineFaderVis::GetHelpText() const {
    return ",/.: Adjust Fade\n"
           "-/=: Adjust Scroll Speed\n"
           "M: Cycle Mirror Mode\n"
           "G: Cycle Gradient\n"
           "S: Cycle Gradient Style";
}

void LineFaderVis::ResetToDefaults() {
    m_scrollSpeed = 5;
    m_fadeStep = 0.10f;
    m_mirrorMode = MirrorMode::BassEdges;
    m_gradient = -1;
    m_gradientStyle = GradientStyle::AcrossLine;
}

void LineFaderVis::SaveState(Config& config, int visIndex) {
    config.lfScrollSpeed = m_scrollSpeed;
    config.lfFadeStep = m_fadeStep;
    config.lfMirrorMode = (int)m_mirrorMode;
    config.lfGradient = m_gradient;
    config.lfGradientStyle = (int)m_gradientStyle;
}

void LineFaderVis::LoadState(Config& config, int visIndex) {
    m_scrollSpeed = config.lfScrollSpeed;
    m_fadeStep = std::min(kMaxFadeStep, std::max(kMinFadeStep, config.lfFadeStep));
    m_mirrorMode = (MirrorMode)config.lfMirrorMode;
    m_gradient = config.lfGradient;
    m_gradientStyle = (config.lfGradientStyle == (int)GradientStyle::SolidColourCycle)
                    ? GradientStyle::SolidColourCycle
                    : GradientStyle::AcrossLine;
    // The saved gradient can be gone after gradients.json was edited
    int count = m_gradients ? m_gradients->GetCount() : 0;
    if (m_gradient < 0 || m_gradient >= count) m_gradient = -1;
}

void LineFaderVis::SetGradientLibrary(const GradientLibrary* gradients) {
    m_gradients = gradients;
}
