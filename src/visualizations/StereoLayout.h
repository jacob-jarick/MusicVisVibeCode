#pragma once

// How the two channels are laid across the screen. The left channel always takes the left half and
// the right channel the right half; the names read each half from left to right.
enum class StereoLayout { HighLowHighLow, HighLowLowHigh, LowHighHighLow };

constexpr StereoLayout DEFAULT_STEREO_LAYOUT = StereoLayout::LowHighHighLow;  // Bass at the edges

inline StereoLayout NextStereoLayout(StereoLayout layout) {
    return (StereoLayout)(((int)layout + 1) % 3);
}

// Saved values outside the range fall back to the default
inline StereoLayout ToStereoLayout(int value) {
    return (value >= 0 && value < 3) ? (StereoLayout)value : DEFAULT_STEREO_LAYOUT;
}

inline const char* StereoLayoutName(StereoLayout layout) {
    switch (layout) {
        case StereoLayout::HighLowHighLow: return "High to Low | High to Low";
        case StereoLayout::HighLowLowHigh: return "High to Low | Low to High";
        default: return "Low to High | High to Low";
    }
}

// True if this channel (0 = left, 1 = right) has its bass at the left end of its half
inline bool BassOnLeft(StereoLayout layout, int channel) {
    return layout == (channel == 0 ? StereoLayout::LowHighHighLow : StereoLayout::HighLowLowHigh);
}
