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
    float Scale = 1.0f;         // Auto gain currently applied to VolumeAdjusted
    float Loudness = -120.0f;   // dB, A-weighted, both channels, without auto gain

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
    void ClearForSilence();

    AudioData m_data;
    std::atomic<bool> m_running;
    std::thread m_audioThread;
    mutable std::mutex m_mutex;  // Guards m_data
    std::condition_variable m_initCv;
    bool m_initDone = false;
    bool m_initOk = false;
    LARGE_INTEGER m_frequency;
};
