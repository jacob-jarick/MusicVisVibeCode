#include "AudioEngine.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <cmath>
#include <complex>
#include <iostream>

#define M_PI 3.14159265358979323846

AudioEngine::AudioEngine() : m_running(false) {
    QueryPerformanceFrequency(&m_frequency);
    QueryPerformanceCounter(&m_lastTime);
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

    // FFT buffer
    const int FFT_SIZE = 512; // 256 bins
    std::vector<float> sampleBuffer;
    sampleBuffer.reserve(FFT_SIZE);

    // Stereo data is analysed separately from the mono mix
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
                    // Mix down to mono, and separately to left and right
                    float sample = 0;
                    float leftSample = 0;
                    float rightSample = 0;
                    for (int c = 0; c < channels; c++) {
                        const float value = pFloatData[i * channels + c];
                        sample += value;
                        leftSample += value * mix.left[c];
                        rightSample += value * mix.right[c];
                    }
                    sample /= channels;
                    
                    sampleBuffer.push_back(sample);

                    if (sampleBuffer.size() >= FFT_SIZE) {
                        PerformFFT(sampleBuffer);
                        sampleBuffer.clear();
                    }

                    if (stereo.AddSample(leftSample, rightSample)) {
                        LARGE_INTEGER now;
                        QueryPerformanceCounter(&now);
                        stereo.Analyze(SecondsSince(lastStereoTime, now), left, right);
                        lastStereoTime = now;

                        std::lock_guard<std::mutex> lock(m_mutex);
                        m_data.Left = left;
                        m_data.Right = right;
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
            sampleBuffer.clear();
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
    const int historyIndex = m_data.historyIndex;
    m_data = AudioData{};
    m_data.Scale = scale;
    m_data.historyIndex = historyIndex;
}

void AudioEngine::PerformFFT(std::vector<float>& samples) {
    const int FFT_SIZE = 512;
    if (samples.size() < FFT_SIZE) return;

    // DC Removal (High-pass filter)
    float sum = 0.0f;
    for (float s : samples) sum += s;
    float mean = sum / samples.size();
    for (float& s : samples) s -= mean;

    std::vector<std::complex<float>> complexSamples(FFT_SIZE);
    for (int i = 0; i < FFT_SIZE; i++) {
        // Apply Hanning window
        float window = 0.5f * (1.0f - cos(2.0f * M_PI * i / (FFT_SIZE - 1)));
        complexSamples[i] = samples[i] * window;
    }

    Fft(complexSamples);

    // Update Data. This runs on the audio thread; the renderer reads snapshots through GetData()
    std::lock_guard<std::mutex> lock(m_mutex);

    // Update History Index
    m_data.historyIndex = (m_data.historyIndex + 1) % 60;

    float maxVal = 0.0f;

    for (int i = 0; i < 256; i++) {
        float magnitude = std::abs(complexSamples[i]);
        // Logarithmic scaling or simple magnitude? Let's stick to magnitude for now, maybe sqrt
        magnitude = sqrt(magnitude); 
        
        m_data.Spectrum[i] = magnitude;
        m_data.History[m_data.historyIndex][i] = magnitude;

        if (magnitude > maxVal) maxVal = magnitude;
    }

    // Auto gain, see TrackPeak
    LARGE_INTEGER currentTime;
    QueryPerformanceCounter(&currentTime);
    float deltaTime = (float)(currentTime.QuadPart - m_lastTime.QuadPart) / m_frequency.QuadPart;
    m_lastTime = currentTime;

    // m_data.Scale is the Multiplier (1.0 / Peak).
    // We want to track the Peak.
    float currentPeak = (m_data.Scale > 0.00001f) ? (1.0f / m_data.Scale) : 1.0f;

    m_data.Scale = 1.0f / TrackPeak(currentPeak, maxVal, deltaTime);

    // Normalize
    for (int i = 0; i < 256; i++) {
        m_data.SpectrumNormalized[i] = m_data.Spectrum[i] * m_data.Scale;
        if (m_data.SpectrumNormalized[i] > 1.0f) m_data.SpectrumNormalized[i] = 1.0f;
        
        m_data.HistoryNormalized[m_data.historyIndex][i] = m_data.SpectrumNormalized[i];

        // Calculate Highest Sample
        float highest = 0.0f;
        for (int h = 0; h < 6; h++) {
            int idx = (m_data.historyIndex - h + 60) % 60;
            if (m_data.HistoryNormalized[idx][i] > highest) {
                highest = m_data.HistoryNormalized[idx][i];
            }
        }
        m_data.SpectrumHighestSample[i] = highest;
    }
}
