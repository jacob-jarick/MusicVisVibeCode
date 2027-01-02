#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

// One channel of the stereo data: 256 log spaced buckets from low to high, all 0-1
struct ChannelSpectrum {
    float VolumeAdjusted[256] = {0};
    float VolumeAdjustedRecentPeak[256] = {0};
    float AsHeard[256] = {0};
    float AsHeardRecentPeak[256] = {0};
    float TrebleLifted[256] = {0};
    float TrebleLiftedRecentPeak[256] = {0};
};

// Auto gain: the peak jumps up to a louder level at once and drifts down slowly. The gain is 1 / peak.
inline float TrackPeak(float peak, float frameMax, float seconds) {
    constexpr float DECAY_PER_SECOND = 0.10f;
    constexpr float MIN_PEAK = 0.667f;  // Caps the gain at 1.5
    return std::max({peak * std::exp(-DECAY_PER_SECOND * seconds), frameMax, MIN_PEAK});
}

// In place radix-2 FFT; the size must be a power of two
void Fft(std::vector<std::complex<float>>& x);

// How much each interleaved device channel contributes to Left and Right
struct StereoMix {
    std::vector<float> left;
    std::vector<float> right;

    // channelMask is the WAVEFORMATEXTENSIBLE speaker mask, 0 if the device gives none
    static StereoMix For(int channels, unsigned long channelMask);
};

class StereoAnalyzer {
public:
    explicit StereoAnalyzer(int sampleRate);

    // Buffers one sample per channel. True when enough new audio has arrived to call Analyze().
    bool AddSample(float left, float right);

    // Writes both channels. 'seconds' is the time since the previous call, for the auto gain.
    void Analyze(float seconds, ChannelSpectrum& left, ChannelSpectrum& right);

    // The auto gain on VolumeAdjusted and the A-weighted level in dB, as of the last Analyze()
    float GetGain() const { return 1.0f / m_peak[0]; }
    float GetLoudness() const { return m_loudness; }

    // Forgets buffered audio and recent peaks. The auto gain is kept.
    void Clear();

private:
    static constexpr int BUCKETS = 256;
    static constexpr int FIELDS = 3;  // VolumeAdjusted, AsHeard, TrebleLifted
    static constexpr int RECENT = 6;  // Readings covered by the RecentPeak arrays

    struct Bucket {
        float centre;   // Position of the centre frequency, in FFT bins
        int firstBin;   // Whole bins inside the bucket (none if firstBin > lastBin)
        int lastBin;
        float weight[FIELDS];
    };

    // Fills the bucket levels and returns the channel's A-weighted energy
    float ReadLevels(const std::vector<float>& samples, float* levels);

    int m_size;  // FFT window length
    int m_hop;   // New samples between readings
    int m_write = 0;
    int m_pending = 0;
    int m_recentNext = 0;
    std::vector<float> m_samples[2];  // Ring buffers
    std::vector<float> m_window;
    std::vector<std::complex<float>> m_work;
    std::vector<float> m_magnitudes;
    std::vector<float> m_loudnessWeights;  // A-weighting per FFT bin, as a power gain
    std::vector<float> m_recent[2][FIELDS];
    Bucket m_buckets[BUCKETS];
    float m_peak[FIELDS] = {0};  // Shared by both channels, so their balance survives
    float m_loudness = -120.0f;
};
