#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <string>
#include <memory>
#include "../audio/AudioEngine.h"
#include "../Config.h"
#include "../Gradients.h"
#include "../visualizations/BaseVisualization.h"

using namespace DirectX;

class Renderer {
public:
    Renderer(AudioEngine& audioEngine);
    ~Renderer();

    bool Initialize(HINSTANCE hInstance, int width, int height, int startVis = -1);
    void Run(float timeoutSeconds = 0.0f, float snapshotSeconds = 0.0f);

private:
    static LRESULT CALLBACK WindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    void Render();

    AudioEngine& m_audioEngine;
    HWND m_hwnd;
    int m_width;
    int m_height;

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    IDXGISwapChain* m_swapChain = nullptr;
    ID3D11RenderTargetView* m_renderTargetView = nullptr;

    ID3D11VertexShader* m_vertexShader = nullptr;
    ID3D11PixelShader* m_pixelShader = nullptr;
    ID3D11InputLayout* m_inputLayout = nullptr;
    ID3D11Buffer* m_vertexBuffer = nullptr;

    // Visualization State
    enum class Visualization { Spectrum, LineFader, Spectrum2, Circle, OutRun, LineRacer };
    Visualization m_currentVis = Visualization::Spectrum;

    // Visualization instances
    std::unique_ptr<BaseVisualization> m_visualizations[Config::VIS_COUNT];

    LARGE_INTEGER m_lastTime;
    LARGE_INTEGER m_frequency;
    float m_fps = 0.0f;
    int m_frameCount = 0;
    float m_timeElapsed = 0.0f;
    float m_timeoutSeconds = 0.0f;
    float m_snapshotSeconds = 0.0f;
    bool m_snapshotTaken = false;
    bool m_screenshotRequested = false;  // F12, captured before Present
    float m_runningTime = 0.0f;

    // OSD State
    bool m_showHelp = false;
    bool m_showInfo = false;
    bool m_showClock = false;
    bool m_showDisableMenu = false;
    bool m_useNormalized = true;
    bool m_isFullscreen = false;
    
    // Config
    Config m_config;

    // Shared color gradients (gradients.json)
    GradientLibrary m_gradients;
    
    // Text Rendering
    ID3D11Texture2D* m_textTexture = nullptr;
    ID3D11ShaderResourceView* m_textSRV = nullptr;
    
    // Clock Rendering (separate from text OSD)
    ID3D11Texture2D* m_clockTexture = nullptr;
    ID3D11ShaderResourceView* m_clockSRV = nullptr;
    ID3D11PixelShader* m_clockShader = nullptr;
    std::string m_clockText;  // What the texture currently shows
    int m_clockWidth = 0;
    int m_clockHeight = 0;

    // Help/Info overlays (clock look at 75% of the clock font)
    ID3D11Texture2D* m_glowTexture = nullptr;
    ID3D11ShaderResourceView* m_glowSRV = nullptr;
    std::string m_glowText;  // What the texture currently shows
    int m_glowWidth = 0;
    int m_glowHeight = 0;
    float m_glowTimer = 1.0f;  // Rate limit for the live Info values
    
    ID3D11SamplerState* m_samplerState = nullptr;
    ID3D11BlendState* m_blendState = nullptr;
    
    // Background
    ID3D11Texture2D* m_backgroundTexture = nullptr;
    ID3D11ShaderResourceView* m_backgroundSRV = nullptr;
    bool m_showBackground = false;
    float m_bgAspectRatio = 1.0f;
    std::wstring m_currentBgPath;
    std::vector<std::wstring> m_backgroundFiles;
    int m_currentBgIndex = -1;
    ULONG_PTR m_gdiplusToken = 0;
    
    void ScanBackgrounds();
    void LoadBackground(int index);
    void LoadRandomBackground();
    
    void HandleInput(WPARAM key);
    void RenderOSD();
    void RenderClock();
    void UpdateTextTexture(const std::string& text, bool rightAlign = false);
    void UpdateGlowTexture(const std::string& text, float fontScale, bool rightAlign,
                           ID3D11Texture2D*& texture, ID3D11ShaderResourceView*& srv,
                           int& outWidth, int& outHeight, std::string& cachedText);
    void DrawGlowQuad(ID3D11ShaderResourceView* srv, int width, int height);
    void CreateTextResources();
    void SaveSnapshot(const std::string& filename);
    void CopyScreenshotToClipboard();
    
    // Config & Visualization Management
    void LoadConfigIntoState();
    void SaveStateToConfig();
    void ResetToDefaults();
    std::string GetVisualizationName(int vis);
    int GetNextEnabledVis(int currentVis, bool forward = true);
};
