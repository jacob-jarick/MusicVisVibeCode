#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>

// One named gradient from gradients.json: a list of colors that blend into each other
struct Gradient {
    std::string name;
    std::vector<DirectX::XMFLOAT4> colors;  // RGB, alpha is always 1

    // Color at t in [0,1]. Wraps around, so the gradient loops back to the start
    DirectX::XMFLOAT4 Sample(float t) const;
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
