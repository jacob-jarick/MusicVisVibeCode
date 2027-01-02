#include "StereoAnalyzer.h"

namespace {
    constexpr float PI = 3.14159265f;
    constexpr float MIN_FREQUENCY = 40.0f;
    constexpr float MAX_FREQUENCY = 18000.0f;
    constexpr float MAX_BIN_WIDTH = 25.0f;   // Hz
    constexpr int BASE_SIZE = 2048;
    constexpr float REFERENCE_SIZE = 512.0f;  // Magnitudes are scaled to match a 512 point FFT

    // Amplitude gain of the A-weighting curve, 1.0 at 1 kHz
    float AWeighting(float frequency) {
        double f2 = (double)frequency * frequency;
        double response = (12194.0 * 12194.0 * f2 * f2) /
            ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
        return (float)(response * 1.2589);
    }
}

void Fft(std::vector<std::complex<float>>& x) {
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j |= bit;
        if (i < j) std::swap(x[i], x[j]);
    }

    for (size_t length = 2; length <= n; length <<= 1) {
        const float angle = -2.0f * PI / length;
        for (size_t k = 0; k < length / 2; k++) {
            const std::complex<float> twiddle = std::polar(1.0f, angle * k);
            for (size_t i = k; i < n; i += length) {
                const std::complex<float> t = twiddle * x[i + length / 2];
                x[i + length / 2] = x[i] - t;
                x[i] += t;
            }
        }
    }
}

StereoMix StereoMix::For(int channels, unsigned long channelMask) {
    StereoMix mix{std::vector<float>(channels, 0.0f), std::vector<float>(channels, 0.0f)};
    if (channels == 1) {
        mix.left[0] = mix.right[0] = 1.0f;
        return mix;
    }
    if (channelMask == 0) channelMask = 0x3;  // Front left and right

    // Channels are interleaved in the order of the mask bits
    const float shared = 0.707f;
    int channel = 0;
    for (int bit = 0; bit < 32 && channel < channels; bit++) {
        const unsigned long speaker = 1ul << bit;
        if (!(channelMask & speaker)) continue;

        if (speaker == 0x1) mix.left[channel] = 1.0f;                   // Front left
        else if (speaker == 0x2) mix.right[channel] = 1.0f;             // Front right
        else if (speaker & (0x4 | 0x8 | 0x100)) {                       // Centre, LFE, rear centre
            mix.left[channel] = mix.right[channel] = shared;
        } else if (speaker & (0x10 | 0x40 | 0x200)) mix.left[channel] = shared;   // Rear / side left
        else if (speaker & (0x20 | 0x80 | 0x400)) mix.right[channel] = shared;    // Rear / side right
        channel++;
    }
    return mix;
}

StereoAnalyzer::StereoAnalyzer(int sampleRate) {
    m_size = BASE_SIZE;
    while ((float)sampleRate / m_size > MAX_BIN_WIDTH) m_size *= 2;
    m_hop = m_size / 4;

    m_window.resize(m_size);
    for (int i = 0; i < m_size; i++) {
        m_window[i] = 0.5f * (1.0f - std::cos(2.0f * PI * i / (m_size - 1)));
    }
    m_work.resize(m_size);
    m_magnitudes.resize(m_size / 2 + 1);
    for (int c = 0; c < 2; c++) {
        m_samples[c].assign(m_size, 0.0f);
        for (int f = 0; f < FIELDS; f++) m_recent[c][f].assign(RECENT * BUCKETS, 0.0f);
    }

    const float binWidth = (float)sampleRate / m_size;
    m_loudnessWeights.assign(m_size / 2, 0.0f);
    for (int i = 1; i < m_size / 2; i++) {
        const float gain = AWeighting(i * binWidth);
        m_loudnessWeights[i] = gain * gain;
    }

    const float step = std::pow(MAX_FREQUENCY / MIN_FREQUENCY, 1.0f / BUCKETS);
    for (int i = 0; i < BUCKETS; i++) {
        const float low = MIN_FREQUENCY * std::pow(step, (float)i);
        const float high = low * step;
        const float centre = std::sqrt(low * high);

        Bucket& bucket = m_buckets[i];
        bucket.centre = centre / binWidth;
        bucket.firstBin = (int)std::ceil(low / binWidth);
        bucket.lastBin = std::min((int)std::floor(high / binWidth), m_size / 2);
        // The levels are square roots of magnitude, so the gains are square rooted too
        bucket.weight[0] = 1.0f;
        bucket.weight[1] = std::sqrt(AWeighting(centre));
        bucket.weight[2] = std::pow(centre / 1000.0f, 0.25f);  // +3 dB per octave
    }
}

bool StereoAnalyzer::AddSample(float left, float right) {
    m_samples[0][m_write] = left;
    m_samples[1][m_write] = right;
    m_write = (m_write + 1) % m_size;

    if (++m_pending < m_hop) return false;
    m_pending = 0;
    return true;
}

// Square root magnitude of one channel in each log spaced bucket
float StereoAnalyzer::ReadLevels(const std::vector<float>& samples, float* levels) {
    float mean = 0.0f;
    for (float s : samples) mean += s;
    mean /= m_size;

    for (int i = 0; i < m_size; i++) {
        m_work[i] = (samples[(m_write + i) % m_size] - mean) * m_window[i];  // Oldest first
    }
    Fft(m_work);

    const float scale = REFERENCE_SIZE / m_size;
    for (int i = 0; i <= m_size / 2; i++) m_magnitudes[i] = std::abs(m_work[i]) * scale;

    for (int i = 0; i < BUCKETS; i++) {
        const Bucket& bucket = m_buckets[i];
        float magnitude = 0.0f;
        const int below = (int)bucket.centre;
        if (below < m_size / 2) {  // Buckets above half the sample rate stay empty
            magnitude = m_magnitudes[below] + (m_magnitudes[below + 1] - m_magnitudes[below]) * (bucket.centre - below);
            for (int bin = bucket.firstBin; bin <= bucket.lastBin; bin++) {
                magnitude = std::max(magnitude, m_magnitudes[bin]);
            }
        }
        levels[i] = std::sqrt(magnitude);
    }

    float energy = 0.0f;
    for (int i = 1; i < m_size / 2; i++) energy += m_magnitudes[i] * m_magnitudes[i] * m_loudnessWeights[i];
    return energy;
}

void StereoAnalyzer::Analyze(float seconds, ChannelSpectrum& left, ChannelSpectrum& right) {
    using Field = float (ChannelSpectrum::*)[BUCKETS];
    static const Field CURRENT[FIELDS] = {
        &ChannelSpectrum::VolumeAdjusted, &ChannelSpectrum::AsHeard, &ChannelSpectrum::TrebleLifted};
    static const Field RECENT_PEAK[FIELDS] = {
        &ChannelSpectrum::VolumeAdjustedRecentPeak, &ChannelSpectrum::AsHeardRecentPeak,
        &ChannelSpectrum::TrebleLiftedRecentPeak};

    float levels[2][BUCKETS];
    const float leftEnergy = ReadLevels(m_samples[0], levels[0]);
    const float rightEnergy = ReadLevels(m_samples[1], levels[1]);
    m_loudness = 10.0f * std::log10((leftEnergy + rightEnergy) * 0.5f + 1e-12f);

    ChannelSpectrum* out[2] = {&left, &right};
    for (int f = 0; f < FIELDS; f++) {
        float frameMax = 0.0f;
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < BUCKETS; i++) {
                frameMax = std::max(frameMax, levels[c][i] * m_buckets[i].weight[f]);
            }
        }
        m_peak[f] = TrackPeak(m_peak[f], frameMax, seconds);
        const float gain = 1.0f / m_peak[f];

        for (int c = 0; c < 2; c++) {
            float* current = out[c]->*CURRENT[f];
            float* recentPeak = out[c]->*RECENT_PEAK[f];
            for (int i = 0; i < BUCKETS; i++) {
                current[i] = std::min(1.0f, levels[c][i] * m_buckets[i].weight[f] * gain);
                m_recent[c][f][m_recentNext * BUCKETS + i] = current[i];

                float highest = 0.0f;
                for (int r = 0; r < RECENT; r++) highest = std::max(highest, m_recent[c][f][r * BUCKETS + i]);
                recentPeak[i] = highest;
            }
        }
    }
    m_recentNext = (m_recentNext + 1) % RECENT;
}

void StereoAnalyzer::Clear() {
    m_write = 0;
    m_pending = 0;
    for (int c = 0; c < 2; c++) {
        std::fill(m_samples[c].begin(), m_samples[c].end(), 0.0f);
        for (int f = 0; f < FIELDS; f++) std::fill(m_recent[c][f].begin(), m_recent[c][f].end(), 0.0f);
    }
}
