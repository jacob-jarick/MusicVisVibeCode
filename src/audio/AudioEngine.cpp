#include "AudioEngine.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <iostream>

AudioEngine::AudioEngine() : m_running(false) {
    QueryPerformanceFrequency(&m_frequency);
}

AudioEngine::~AudioEngine() {
    m_running = false;
    if (m_audioThread.joinable()) {
        m_audioThread.join();
    }
}

bool AudioEngine::Initialize() {
    m_running = true;
    m_audioThread = std::thread(&AudioEngine::AudioThread, this);

    // The capture thread does the WASAPI setup and reports back; wait for the verdict
    std::unique_lock<std::mutex> lock(m_mutex);
    m_initCv.wait(lock, [this] { return m_initDone; });
    bool ok = m_initOk;
    lock.unlock();

    if (!ok) {
        m_running = false;
        if (m_audioThread.joinable()) m_audioThread.join();
    }
    return ok;
}

AudioData AudioEngine::GetData() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_data;
}

void AudioEngine::Update() {
    // Main thread updates if necessary
}

void AudioEngine::AudioThread() {
    HRESULT hr;
    CoInitialize(NULL);

    IMMDeviceEnumerator* pEnumerator = NULL;
    IMMDevice* pDevice = NULL;
    IAudioClient* pAudioClient = NULL;
    IAudioCaptureClient* pCaptureClient = NULL;
    WAVEFORMATEX* pwfx = NULL;

    // Set everything up first so Initialize() can report a failure to the caller
    bool ok = false;
    do {
        hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
        if (FAILED(hr)) break;

        hr = pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);
        if (FAILED(hr)) break;

        hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&pAudioClient);
        if (FAILED(hr)) break;

        hr = pAudioClient->GetMixFormat(&pwfx);
        if (FAILED(hr)) break;

        // Initialize for loopback capture
        hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 10000000, 0, pwfx, NULL);
        if (FAILED(hr)) break;

        hr = pAudioClient->GetService(__uuidof(IAudioCaptureClient), (void**)&pCaptureClient);
        if (FAILED(hr)) break;

        hr = pAudioClient->Start();
        if (FAILED(hr)) break;

        ok = true;
    } while (false);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_initOk = ok;
        m_initDone = true;
    }
    m_initCv.notify_all();

    if (!ok) {
        if (pEnumerator) pEnumerator->Release();
        if (pDevice) pDevice->Release();
        if (pAudioClient) pAudioClient->Release();
        if (pCaptureClient) pCaptureClient->Release();
        if (pwfx) CoTaskMemFree(pwfx);
        CoUninitialize();
        return;
    }

    UINT32 packetLength = 0;
    BYTE* pData;
    UINT32 numFramesAvailable;
    DWORD flags;

    // Each channel is analysed separately, see StereoAnalyzer
    unsigned long channelMask = 0;
    if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        channelMask = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(pwfx)->dwChannelMask;
    }
    const StereoMix mix = StereoMix::For(pwfx->nChannels, channelMask);
    StereoAnalyzer stereo(pwfx->nSamplesPerSec);
    ChannelSpectrum left, right;

    LARGE_INTEGER lastStereoTime, lastSoundTime;
    QueryPerformanceCounter(&lastStereoTime);
    lastSoundTime = lastStereoTime;
    bool quiet = true;

    auto SecondsSince = [this](const LARGE_INTEGER& then, const LARGE_INTEGER& now) {
        return (float)(now.QuadPart - then.QuadPart) / m_frequency.QuadPart;
    };

    while (m_running) {
        hr = pCaptureClient->GetNextPacketSize(&packetLength);
        if (FAILED(hr)) break;

        while (packetLength != 0) {
            hr = pCaptureClient->GetBuffer(&pData, &numFramesAvailable, &flags, NULL, NULL);
            if (FAILED(hr)) break;

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_data.playing = (flags & AUDCLNT_BUFFERFLAGS_SILENT) == 0;
            }

            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
                // Process audio data
                // Assuming float format (WAVE_FORMAT_IEEE_FLOAT) which is standard for WASAPI Shared Mode
                float* pFloatData = (float*)pData;
                int channels = pwfx->nChannels;

                QueryPerformanceCounter(&lastSoundTime);
                quiet = false;

                for (UINT32 i = 0; i < numFramesAvailable; i++) {
                    float leftSample = 0;
                    float rightSample = 0;
                    for (int c = 0; c < channels; c++) {
                        const float value = pFloatData[i * channels + c];
                        leftSample += value * mix.left[c];
                        rightSample += value * mix.right[c];
                    }

                    if (stereo.AddSample(leftSample, rightSample)) {
                        LARGE_INTEGER now;
                        QueryPerformanceCounter(&now);
                        stereo.Analyze(SecondsSince(lastStereoTime, now), left, right);
                        lastStereoTime = now;

                        std::lock_guard<std::mutex> lock(m_mutex);
                        m_data.Left = left;
                        m_data.Right = right;
                        m_data.Scale = stereo.GetGain();
                        m_data.Loudness = stereo.GetLoudness();
                    }
                }
            }

            hr = pCaptureClient->ReleaseBuffer(numFramesAvailable);
            if (FAILED(hr)) break;

            hr = pCaptureClient->GetNextPacketSize(&packetLength);
            if (FAILED(hr)) break;
        }

        // Loopback capture stops delivering packets when nothing plays, so stale data means silence
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (!quiet && SecondsSince(lastSoundTime, now) > 0.2f) {
            quiet = true;
            stereo.Clear();
            ClearForSilence();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    pAudioClient->Stop();
    CoTaskMemFree(pwfx);
    if (pEnumerator) pEnumerator->Release();
    if (pDevice) pDevice->Release();
    if (pAudioClient) pAudioClient->Release();
    if (pCaptureClient) pCaptureClient->Release();
    CoUninitialize();
}

void AudioEngine::ClearForSilence() {
    std::lock_guard<std::mutex> lock(m_mutex);
    const float scale = m_data.Scale;
    m_data = AudioData{};
    m_data.Scale = scale;
}
