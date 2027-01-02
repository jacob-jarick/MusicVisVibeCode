#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>

// One named gradient from gradients.json: a list of colors that blend into each other
struct Gradient {
    std::string name;
    std::vector<DirectX::XMFLOAT4> colors;  // RGB, alpha is always 1. Ends on the first colour.
    size_t written = 0;                     // How many of them are in the file
    bool loop = true;                       // "loop": false runs first to last across a bar or line
    bool hasPeakColor = false;
    DirectX::XMFLOAT4 peakColor = { 1.0f, 0.0f, 0.0f, 1.0f };

    // Colour at t in [0,1] across a bar or line
    DirectX::XMFLOAT4 Sample(float t) const;

    // Colour for cycling over time: t wraps, always blending smoothly back to the first colour
    DirectX::XMFLOAT4 Cycle(float t) const;
};

// The shared gradients.json (see Manifest/Manifest.md, "Color Gradients")
class GradientLibrary {
public:
    // Validates the user's copy in ~/.musicvibecode, repairs it from the app default when it is
    // missing or broken, and falls back to one built-in white gradient when both are broken.
    // Warnings are printed to the console. Returns false when the built-in fallback is in use.
    bool Load();

    const std::vector<Gradient>& GetGradients() const { return m_gradients; }
    int GetCount() const { return (int)m_gradients.size(); }

    // Display name: "Plain White" for -1 (no gradient) and for out-of-range indices
    std::string GetName(int index) const;

    const std::vector<std::string>& GetWarnings() const { return m_warnings; }

private:
    std::vector<Gradient> m_gradients;
    std::vector<std::string> m_warnings;

    void Warn(const std::string& message);
};
