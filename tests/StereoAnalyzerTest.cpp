// Feeds known tones through the stereo analysis. From the repo root:
//   g++ -std=c++17 tests/StereoAnalyzerTest.cpp src/audio/StereoAnalyzer.cpp -o StereoAnalyzerTest.exe
#include "../src/audio/StereoAnalyzer.h"
#include <cstdio>
#include <functional>

namespace {
    constexpr int RATE = 48000;
    int failures = 0;

    void Check(bool ok, const char* what, float value) {
        std::printf("%s  %s (%.3f)\n", ok ? "PASS" : "FAIL", what, value);
        if (!ok) failures++;
    }

    float Tone(float frequency, float amplitude, int sample) {
        return amplitude * std::sin(2.0f * 3.14159265f * frequency * sample / RATE);
    }

    void Feed(StereoAnalyzer& analyzer, ChannelSpectrum& left, ChannelSpectrum& right,
              const std::function<float(int)>& leftSignal, const std::function<float(int)>& rightSignal) {
        for (int n = 0; n < RATE / 2; n++) {
            if (analyzer.AddSample(leftSignal(n), rightSignal(n))) analyzer.Analyze(0.01f, left, right);
        }
    }

    // Bucket holding a frequency: 256 log spaced buckets from 40 Hz to 18 kHz
    int BucketOf(float frequency) {
        return (int)(256.0f * std::log(frequency / 40.0f) / std::log(18000.0f / 40.0f));
    }

    int Loudest(const float* values) {
        return (int)(std::max_element(values, values + 256) - values);
    }

    float Near(const float* values, float frequency) {
        int bucket = BucketOf(frequency);
        return *std::max_element(values + bucket - 3, values + bucket + 4);
    }
}

int main() {
    ChannelSpectrum left, right;

    {
        StereoAnalyzer analyzer(RATE);
        Feed(analyzer, left, right, [](int n) { return Tone(200, 0.5f, n); }, [](int n) { return Tone(5000, 0.5f, n); });
        int l = Loudest(left.VolumeAdjusted), r = Loudest(right.VolumeAdjusted);
        Check(std::abs(l - BucketOf(200)) <= 3, "200 Hz lands in its bucket on the left", (float)l);
        Check(std::abs(r - BucketOf(5000)) <= 3, "5 kHz lands in its bucket on the right", (float)r);
        Check(Near(left.VolumeAdjusted, 5000) < 0.1f, "the right tone does not leak into the left", Near(left.VolumeAdjusted, 5000));
    }
    {
        StereoAnalyzer analyzer(RATE);
        Feed(analyzer, left, right, [](int n) { return Tone(1000, 0.5f, n); }, [](int n) { return Tone(1000, 0.05f, n); });
        float ratio = Near(right.VolumeAdjusted, 1000) / Near(left.VolumeAdjusted, 1000);
        Check(std::fabs(ratio - std::sqrt(0.1f)) < 0.02f, "channels share one gain", ratio);
    }
    {
        StereoAnalyzer analyzer(RATE);
        auto both = [](int n) { return Tone(100, 0.4f, n) + Tone(1000, 0.4f, n); };
        Feed(analyzer, left, right, both, both);
        float plain = Near(left.VolumeAdjusted, 100) / Near(left.VolumeAdjusted, 1000);
        float heard = Near(left.AsHeard, 100) / Near(left.AsHeard, 1000);
        float lifted = Near(left.TrebleLifted, 100) / Near(left.TrebleLifted, 1000);
        Check(std::fabs(heard / plain - 0.33f) < 0.05f, "AsHeard cuts 100 Hz by about 19 dB", heard / plain);
        Check(std::fabs(lifted / plain - 0.56f) < 0.05f, "TrebleLifted is 10 dB down at 100 Hz", lifted / plain);

        analyzer.Clear();
        Feed(analyzer, left, right, [](int) { return 0.0f; }, [](int) { return 0.0f; });
        float remaining = left.VolumeAdjustedRecentPeak[Loudest(left.VolumeAdjustedRecentPeak)];
        Check(remaining == 0.0f, "Clear forgets old audio", remaining);
    }

    {
        StereoAnalyzer analyzer(RATE);
        auto tone = [](int n) { return Tone(1000, 0.5f, n); };
        Feed(analyzer, left, right, tone, tone);
        // A half scale 1 kHz tone: LineRacer's silence threshold relies on this scale
        Check(std::fabs(analyzer.GetLoudness() - 37.9f) < 0.5f, "loudness in dB", analyzer.GetLoudness());
        float quieter = analyzer.GetLoudness();
        Feed(analyzer, left, right, tone, [](int) { return 0.0f; });
        Check(std::fabs(quieter - analyzer.GetLoudness() - 3.0f) < 0.2f, "loudness averages the channels",
              quieter - analyzer.GetLoudness());
    }

    Check(std::fabs(TrackPeak(2.0f, 0.0f, 1.0f) - 1.81f) < 0.01f, "peak drifts down 10% a second", TrackPeak(2.0f, 0.0f, 1.0f));
    Check(TrackPeak(2.0f, 0.0f, 1000.0f) == 0.667f, "peak stops at the gain limit", TrackPeak(2.0f, 0.0f, 1000.0f));

    StereoMix surround = StereoMix::For(6, 0x3F);  // FL FR FC LFE BL BR
    Check(surround.left[0] == 1.0f && surround.right[0] == 0.0f && surround.left[2] == surround.right[2] &&
          surround.left[4] > 0.0f && surround.right[4] == 0.0f, "5.1 folds down by speaker", surround.left[2]);

    return failures;
}
