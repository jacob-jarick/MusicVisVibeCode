#pragma once
#include <vector>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>
#include <windows.h>
#include "StereoAnalyzer.h"

struct AudioData {
    bool playing = false;
    float Spectrum[256] = {0};
    float History[60][256] = {0};
    float Scale = 1.0f;
    float SpectrumNormalized[256] = {0};
    float HistoryNormalized[60][256] = {0};
    float SpectrumHighestSample[256] = {0};
    
    // Helper for circular buffer index
    int historyIndex = 0;

    // Stereo data, replacing the mono fields above one visualization at a time
    ChannelSpectrum Left;
    ChannelSpectrum Right;
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    bool Initialize();
    void Update(); // Called every frame to process data if needed, or data can be updated in background
    AudioData GetData() const; // Snapshot copy, safe to read while the audio thread updates

private:
    void AudioThread();
    void ProcessAudio(const float* buffer, int numFrames);
    void PerformFFT(std::vector<float>& samples);
    void ClearForSilence();

    AudioData m_data;
    std::atomic<bool> m_running;
    std::thread m_audioThread;
    mutable std::mutex m_mutex;  // Guards m_data
    std::condition_variable m_initCv;
    bool m_initDone = false;
    bool m_initOk = false;
    
    // Scaling state
    float m_lastScaleUpdateTime = 0.0f;
    LARGE_INTEGER m_frequency;
    LARGE_INTEGER m_lastTime;
};
