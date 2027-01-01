#include "Renderer.h"
#include "../visualizations/SpectrumVis.h"
#include "../visualizations/LineFaderVis.h"
#include "../visualizations/Spectrum2Vis.h"
#include "../visualizations/CircleVis.h"
#include "../visualizations/OutRunVis.h"
#include "../visualizations/LineRacerVis.h"
#include <vector>
#include <algorithm>
#include <string>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <filesystem>
#include <random>

// Simple Shaders
const char* VS_SRC = R"(
struct VS_INPUT {
    float3 pos : POSITION;
    float4 col : COLOR;
    float2 tex : TEXCOORD;
};
struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
    float2 tex : TEXCOORD;
};
PS_INPUT main(VS_INPUT input) {
    PS_INPUT output;
    output.pos = float4(input.pos, 1.0);
    output.col = input.col;
    output.tex = input.tex;
    return output;
}
)";

const char* PS_SRC = R"(
Texture2D tex : register(t0);
SamplerState sam : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
    float2 tex : TEXCOORD;
};
float4 main(PS_INPUT input) : SV_Target {
    if (input.tex.x < 0) return input.col; // Solid color mode
    
    // Texture mode (OSD)
    float4 texColor = tex.Sample(sam, input.tex);
    // GDI doesn't write alpha correctly, so we use luminance as alpha
    // This assumes white text on black background
    float alpha = dot(texColor.rgb, float3(0.299, 0.587, 0.114));
    return float4(texColor.rgb, alpha) * input.col;
}
)";

// The OSD shader above turns black transparent, so the clock needs one that keeps real alpha
const char* CLOCK_PS_SRC = R"(
Texture2D tex : register(t0);
SamplerState sam : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
    float2 tex : TEXCOORD;
};
float4 main(PS_INPUT input) : SV_Target {
    return tex.Sample(sam, input.tex) * input.col;
}
)";

Renderer::Renderer(AudioEngine& audioEngine) : m_audioEngine(audioEngine) {
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&m_gdiplusToken, &gdiplusStartupInput, NULL);
}

Renderer::~Renderer() {
    // Cleanup all visualizations
    for (int i = 0; i < Config::VIS_COUNT; i++) {
        if (m_visualizations[i]) {
            m_visualizations[i]->Cleanup();
        }
    }
    
    if (m_backgroundSRV) m_backgroundSRV->Release();
    if (m_backgroundTexture) m_backgroundTexture->Release();
    if (m_textSRV) m_textSRV->Release();
    if (m_textTexture) m_textTexture->Release();
    if (m_clockSRV) m_clockSRV->Release();
    if (m_clockTexture) m_clockTexture->Release();
    if (m_glowSRV) m_glowSRV->Release();
    if (m_glowTexture) m_glowTexture->Release();
    if (m_clockShader) m_clockShader->Release();
    if (m_samplerState) m_samplerState->Release();
    if (m_blendState) m_blendState->Release();
    if (m_vertexBuffer) m_vertexBuffer->Release();
    if (m_inputLayout) m_inputLayout->Release();
    if (m_vertexShader) m_vertexShader->Release();
    if (m_pixelShader) m_pixelShader->Release();
    if (m_renderTargetView) m_renderTargetView->Release();
    if (m_swapChain) m_swapChain->Release();
    if (m_context) m_context->Release();
    if (m_device) m_device->Release();
    
    Gdiplus::GdiplusShutdown(m_gdiplusToken);
}

LRESULT CALLBACK Renderer::WindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    Renderer* pRenderer = reinterpret_cast<Renderer*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));

    switch (message) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (pRenderer) {
                pRenderer->HandleInput(wParam);
            }
            return 0;
        case WM_SYSKEYDOWN:
            // F10 is a system key. Handing it to DefWindowProc answers it with SC_KEYMENU and
            // enters the menu-activation modal loop, which never returns to Renderer::Run, so
            // rendering stops and the visualization looks paused. F10 is unbound: swallow it.
            if (wParam == VK_F10) {
                return 0;
            }
            return DefWindowProc(hWnd, message, wParam, lParam);
        case WM_SYSCOMMAND:
            // Same guard for bare ALT / any other menu activation: this app has no menu bar,
            // so never enter that modal loop.
            if ((wParam & 0xFFF0) == SC_KEYMENU) {
                return 0;
            }
            return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return DefWindowProc(hWnd, message, wParam, lParam);
}

bool Renderer::Initialize(HINSTANCE hInstance, int width, int height, int startVis) {
    m_width = width;
    m_height = height;
    QueryPerformanceFrequency(&m_frequency);
    QueryPerformanceCounter(&m_lastTime);

    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WindowProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, "MusicVisVibeCode", NULL };
    RegisterClassEx(&wc);
    m_hwnd = CreateWindow("MusicVisVibeCode", "MusicVisVibeCode", WS_OVERLAPPEDWINDOW, 100, 100, width, height, NULL, NULL, wc.hInstance, NULL);

    SetWindowLongPtr(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    DXGI_SWAP_CHAIN_DESC scd = {0};
    scd.BufferCount = 1;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.Width = width;
    scd.BufferDesc.Height = height;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = m_hwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;

    D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &scd, &m_swapChain, &m_device, NULL, &m_context);

    ID3D11Texture2D* pBackBuffer;
    m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&pBackBuffer);
    m_device->CreateRenderTargetView(pBackBuffer, NULL, &m_renderTargetView);
    pBackBuffer->Release();

    m_context->OMSetRenderTargets(1, &m_renderTargetView, NULL);

    D3D11_VIEWPORT viewport = { 0, 0, (float)width, (float)height, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &viewport);
    
    // Create Rasterizer State (Disable Culling)
    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.AntialiasedLineEnable = FALSE;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthBias = 0;
    rasterDesc.DepthBiasClamp = 0.0f;
    rasterDesc.DepthClipEnable = TRUE;
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.FrontCounterClockwise = FALSE;
    rasterDesc.MultisampleEnable = FALSE;
    rasterDesc.ScissorEnable = FALSE;
    rasterDesc.SlopeScaledDepthBias = 0.0f;

    ID3D11RasterizerState* pRasterState = nullptr;
    m_device->CreateRasterizerState(&rasterDesc, &pRasterState);
    m_context->RSSetState(pRasterState);
    if(pRasterState) pRasterState->Release();

    // Compile Shaders
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    D3DCompile(VS_SRC, strlen(VS_SRC), NULL, NULL, NULL, "main", "vs_4_0", 0, 0, &vsBlob, NULL);
    D3DCompile(PS_SRC, strlen(PS_SRC), NULL, NULL, NULL, "main", "ps_4_0", 0, 0, &psBlob, NULL);

    m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &m_vertexShader);
    m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &m_pixelShader);

    ID3DBlob* clockBlob = nullptr;
    D3DCompile(CLOCK_PS_SRC, strlen(CLOCK_PS_SRC), NULL, NULL, NULL, "main", "ps_4_0", 0, 0, &clockBlob, NULL);
    m_device->CreatePixelShader(clockBlob->GetBufferPointer(), clockBlob->GetBufferSize(), NULL, &m_clockShader);
    clockBlob->Release();

    D3D11_INPUT_ELEMENT_DESC ied[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    m_device->CreateInputLayout(ied, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout);

    // Create Dynamic Vertex Buffer
    D3D11_BUFFER_DESC bd = {0};
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.ByteWidth = sizeof(Vertex) * 300000; // Enough for complex visualizations
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    m_device->CreateBuffer(&bd, NULL, &m_vertexBuffer);

    // Create Blend State for Alpha Blending (Text)
    D3D11_BLEND_DESC blendDesc = {0};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    m_device->CreateBlendState(&blendDesc, &m_blendState);

    // Create Sampler State
    D3D11_SAMPLER_DESC sampDesc;
    ZeroMemory(&sampDesc, sizeof(sampDesc));
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampDesc.MinLOD = 0;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    m_device->CreateSamplerState(&sampDesc, &m_samplerState);

    CreateTextResources();

    // Initialize visualizations
    m_visualizations[0] = std::make_unique<SpectrumVis>();
    m_visualizations[1] = std::make_unique<LineFaderVis>();
    m_visualizations[2] = std::make_unique<Spectrum2Vis>();
    m_visualizations[3] = std::make_unique<CircleVis>();
    m_visualizations[4] = std::make_unique<OutRunVis>();
    m_visualizations[5] = std::make_unique<LineRacerVis>();

    // Load the shared color gradients (validates gradients.json and repairs the user copy)
    m_gradients.Load();

    // Initialize all visualizations
    for (int i = 0; i < Config::VIS_COUNT; i++) {
        m_visualizations[i]->Initialize(m_device, m_context, width, height);
        m_visualizations[i]->SetGradientLibrary(&m_gradients);
    }

    // Load config and apply settings
    m_config.Load();
    LoadConfigIntoState();

    // Apply command line visualization override (after config load)
    if (startVis >= 0 && startVis < Config::VIS_COUNT) {
        m_currentVis = (Visualization)startVis;
    }
    
    // Mark as dirty so it saves periodically
    m_config.isDirty = true;
    
    // If no background set, start with a random one
    if (!m_showBackground || m_currentBgIndex < 0) {
        m_showBackground = true;
        LoadRandomBackground();
    }

    ShowWindow(m_hwnd, SW_SHOWDEFAULT);
    if (m_isFullscreen && m_swapChain) {
        m_swapChain->SetFullscreenState(TRUE, NULL);
    }
    return true;
}

void Renderer::Run(float timeoutSeconds, float snapshotSeconds) {
    m_timeoutSeconds = timeoutSeconds;
    m_snapshotSeconds = snapshotSeconds;
    m_snapshotTaken = false;
    m_runningTime = 0.0f;

    MSG msg = {0};
    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        } else {
            Render();

            // Periodically save config if dirty (every 5 seconds)
            m_config.timeSinceLastSave += 0.016f; // Approximate frame time
            if (m_config.isDirty && m_config.timeSinceLastSave >= 5.0f) {
                m_config.Save();
                m_config.timeSinceLastSave = 0.0f;
            }

            // Check snapshot
            if (m_snapshotSeconds > 0.0f && !m_snapshotTaken && m_runningTime >= m_snapshotSeconds) {
                std::cout << "Taking snapshot at " << m_snapshotSeconds << "s..." << std::endl;
                SaveSnapshot("snapshot.png");
                m_snapshotTaken = true;
            }

            // Check timeout
            if (m_timeoutSeconds > 0.0f && m_runningTime >= m_timeoutSeconds) {
                std::cout << "Timeout reached (" << m_timeoutSeconds << "s), exiting..." << std::endl;
                // Save config before exit
                if (m_config.isDirty) {
                    SaveStateToConfig();
                    m_config.Save();
                }
                PostQuitMessage(0);
            }
        }
    }
    
    // Save config on exit
    if (m_config.isDirty) {
        SaveStateToConfig();
        m_config.Save();
    }
}

void Renderer::Render() {
    LARGE_INTEGER currentTime;
    QueryPerformanceCounter(&currentTime);
    float deltaTime = (float)(currentTime.QuadPart - m_lastTime.QuadPart) / m_frequency.QuadPart;
    m_lastTime = currentTime;
    m_runningTime += deltaTime;
    m_glowTimer += deltaTime;
    float clearColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    m_context->ClearRenderTargetView(m_renderTargetView, clearColor);

    // Set Common States
    m_context->OMSetBlendState(m_blendState, NULL, 0xffffffff);
    m_context->PSSetSamplers(0, 1, &m_samplerState);

    // Draw Background
    const bool drawBackground = m_showBackground && m_backgroundSRV && m_currentVis != Visualization::OutRun;
    if (drawBackground) {
        float screenAR = (float)m_width / (float)m_height;
        float imageAR = m_bgAspectRatio;
        
        float uMin = 0.0f, uMax = 1.0f;
        float vMin = 0.0f, vMax = 1.0f;
        
        if (screenAR > imageAR) {
            // Screen is wider than image. Match width. Crop height.
            float range = imageAR / screenAR;
            vMin = 0.5f - range * 0.5f;
            vMax = 0.5f + range * 0.5f;
        } else {
            // Screen is taller than image. Match height. Crop width.
            float range = screenAR / imageAR;
            uMin = 0.5f - range * 0.5f;
            uMax = 0.5f + range * 0.5f;
        }

        // Full screen quad with adjusted UVs
        std::vector<Vertex> bgVertices = {
            { {-1.0f, 1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMin, vMin} },
            { {1.0f, 1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMax, vMin} },
            { {-1.0f, -1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMin, vMax} },
            { {1.0f, 1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMax, vMin} },
            { {1.0f, -1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMax, vMax} },
            { {-1.0f, -1.0f, 0.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {uMin, vMax} }
        };

        D3D11_MAPPED_SUBRESOURCE ms;
        m_context->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
        memcpy(ms.pData, bgVertices.data(), bgVertices.size() * sizeof(Vertex));
        m_context->Unmap(m_vertexBuffer, 0);

        UINT stride = sizeof(Vertex);
        UINT offset = 0;
        m_context->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
        m_context->IASetInputLayout(m_inputLayout);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->VSSetShader(m_vertexShader, NULL, 0);
        m_context->PSSetShader(m_pixelShader, NULL, 0);
        m_context->PSSetShaderResources(0, 1, &m_backgroundSRV);

        m_context->Draw(bgVertices.size(), 0);
        
        // Unbind SRV
        ID3D11ShaderResourceView* nullSRV = nullptr;
        m_context->PSSetShaderResources(0, 1, &nullSRV);
    }

    // FPS Calculation
    m_frameCount++;
    m_timeElapsed += deltaTime;
    if (m_timeElapsed >= 1.0f) {
        m_fps = (float)m_frameCount / m_timeElapsed;
        m_frameCount = 0;
        m_timeElapsed = 0.0f;
    }

    // Update current visualization
    AudioData audioData = m_audioEngine.GetData();
    int visIndex = (int)m_currentVis;
    if (visIndex >= 0 && visIndex < Config::VIS_COUNT && m_visualizations[visIndex]) {
        m_visualizations[visIndex]->SetBackgroundVisible(drawBackground);
        m_visualizations[visIndex]->Update(deltaTime, audioData, m_useNormalized,
                                          m_vertexBuffer, m_inputLayout,
                                          m_vertexShader, m_pixelShader);
    }
    
    RenderOSD();

    // F12: copy the finished frame while the back buffer still holds it
    if (m_screenshotRequested) {
        m_screenshotRequested = false;
        CopyScreenshotToClipboard();
    }

    m_swapChain->Present(1, 0);
}

void Renderer::CreateTextResources() {
    // Create a texture for text rendering (GDI compatible)
    D3D11_TEXTURE2D_DESC desc = {0};
    desc.Width = 1024;
    desc.Height = 1024;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM; // GDI compatible format
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_GDI_COMPATIBLE;

    m_device->CreateTexture2D(&desc, NULL, &m_textTexture);
    m_device->CreateShaderResourceView(m_textTexture, NULL, &m_textSRV);
}

namespace {
    // Clock look
    constexpr float CLOCK_FONT_SCALE = 1.0f / 16.0f;  // Fraction of screen height
    constexpr float CLOCK_TEXT_OPACITY = 0.7f;
    constexpr float CLOCK_HALO_OPACITY = 0.75f;
    constexpr float CLOCK_HALO_SPREAD = 2.5f;         // Strengthens the blur around thin strokes

    // Help and Info overlays use the clock look at 75% of the clock font
    constexpr float OSD_FONT_SCALE = CLOCK_FONT_SCALE * 0.75f;
    constexpr float OSD_REBUILD_INTERVAL = 0.1f;      // Rate limit for the live Info values

    // Box blurs each row and writes the result transposed, so two calls blur both directions
    std::vector<float> BlurAndTranspose(const std::vector<float>& source, int width, int height, int radius) {
        std::vector<float> result(source.size());
        for (int y = 0; y < height; y++) {
            const float* row = &source[y * width];
            float sum = 0.0f;
            for (int x = 0; x < radius && x < width; x++) sum += row[x];
            for (int x = 0; x < width; x++) {
                if (x + radius < width) sum += row[x + radius];
                if (x > radius) sum -= row[x - radius - 1];
                result[x * height + y] = sum / (2 * radius + 1);
            }
        }
        return result;
    }
}

// Renders the text and its halo into a texture that matches screen pixels one to one
void Renderer::UpdateGlowTexture(const std::string& text, float fontScale, bool rightAlign,
                                 ID3D11Texture2D*& texture, ID3D11ShaderResourceView*& srv,
                                 int& outWidth, int& outHeight, std::string& cachedText) {
    std::wstring wide(text.begin(), text.end());

    Gdiplus::StringFormat format;
    format.SetAlignment(rightAlign ? Gdiplus::StringAlignmentFar : Gdiplus::StringAlignmentNear);

    // Measure, shrinking the font until the overlay fits on screen
    float fontSize = m_height * fontScale;
    int radius = 1;
    int padding = 2;
    int textWidth = 0;
    int textHeight = 0;
    for (int attempt = 0; attempt < 8; attempt++) {
        radius = std::max(1, (int)(fontSize / 9.0f));
        padding = radius * 3 + 2;  // Room for the halo to fade out

        Gdiplus::Font probeFont(L"Consolas", fontSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Bitmap probe(1, 1, PixelFormat32bppARGB);
        Gdiplus::Graphics measure(&probe);
        Gdiplus::RectF bounds;
        measure.MeasureString(wide.c_str(), -1, &probeFont, Gdiplus::PointF(0.0f, 0.0f), &format, &bounds);

        textWidth = (int)ceilf(bounds.Width);
        textHeight = (int)ceilf(bounds.Height);
        bool fits = textHeight + padding * 2 <= m_height && textWidth + padding * 2 <= m_width;
        if (fits || fontSize <= 10.0f) break;

        // Scale the font down to the size that fits and measure again
        float overflow = std::max((float)(textHeight + padding * 2) / m_height,
                                  (float)(textWidth + padding * 2) / m_width);
        fontSize = std::max(10.0f, fontSize / overflow * 0.98f);
    }

    Gdiplus::Font font(L"Consolas", fontSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    int width = textWidth + padding * 2;
    int height = textHeight + padding * 2;

    // White on black, so any colour channel is the letter coverage
    Gdiplus::Bitmap bitmap(width, height, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color(255, 0, 0, 0));
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        Gdiplus::SolidBrush brush(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::RectF layout((float)padding, (float)padding, (float)textWidth, (float)textHeight);
        graphics.DrawString(wide.c_str(), -1, &font, layout, &format, &brush);
    }

    std::vector<float> coverage(width * height);
    Gdiplus::BitmapData data;
    Gdiplus::Rect rect(0, 0, width, height);
    if (bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) return;
    for (int y = 0; y < height; y++) {
        const BYTE* source = (const BYTE*)data.Scan0 + y * data.Stride;
        for (int x = 0; x < width; x++) coverage[y * width + x] = source[x * 4] / 255.0f;
    }
    bitmap.UnlockBits(&data);

    std::vector<float> blurred = coverage;
    for (int pass = 0; pass < 3; pass++) {
        blurred = BlurAndTranspose(blurred, width, height, radius);
        blurred = BlurAndTranspose(blurred, height, width, radius);
    }

    std::vector<BYTE> pixels(width * height * 4);
    for (int i = 0; i < width * height; i++) {
        float textAlpha = CLOCK_TEXT_OPACITY * coverage[i];
        // No halo underneath the letters, so the visualization shows through them
        float haloAlpha = std::min(1.0f, blurred[i] * CLOCK_HALO_SPREAD) * CLOCK_HALO_OPACITY * (1.0f - coverage[i]);
        float alpha = textAlpha + haloAlpha;
        BYTE grey = alpha > 0.0f ? (BYTE)(255.0f * textAlpha / alpha + 0.5f) : 0;
        pixels[i * 4] = pixels[i * 4 + 1] = pixels[i * 4 + 2] = grey;
        pixels[i * 4 + 3] = (BYTE)(255.0f * alpha + 0.5f);
    }

    if (srv) { srv->Release(); srv = nullptr; }
    if (texture) { texture->Release(); texture = nullptr; }

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = pixels.data();
    initData.SysMemPitch = width * 4;

    if (FAILED(m_device->CreateTexture2D(&desc, &initData, &texture))) return;
    m_device->CreateShaderResourceView(texture, NULL, &srv);
    outWidth = width;
    outHeight = height;
    cachedText = text;
}

// Draws a glow texture flush with the top right corner, one texel per screen pixel
void Renderer::DrawGlowQuad(ID3D11ShaderResourceView* srv, int width, int height) {
    if (!srv) return;

    // Flush with the top right corner; the texture's own padding is the margin
    float x = 1.0f - 2.0f * width / m_width;
    float y = 1.0f - 2.0f * height / m_height;
    XMFLOAT4 white = {1.0f, 1.0f, 1.0f, 1.0f};

    Vertex vertices[6] = {
        { {x, 1.0f, 0.0f}, white, {0.0f, 0.0f} },
        { {1.0f, 1.0f, 0.0f}, white, {1.0f, 0.0f} },
        { {x, y, 0.0f}, white, {0.0f, 1.0f} },
        { {1.0f, 1.0f, 0.0f}, white, {1.0f, 0.0f} },
        { {1.0f, y, 0.0f}, white, {1.0f, 1.0f} },
        { {x, y, 0.0f}, white, {0.0f, 1.0f} }
    };

    D3D11_MAPPED_SUBRESOURCE ms;
    m_context->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, vertices, sizeof(vertices));
    m_context->Unmap(m_vertexBuffer, 0);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
    m_context->IASetInputLayout(m_inputLayout);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_vertexShader, NULL, 0);
    m_context->PSSetShader(m_clockShader, NULL, 0);
    m_context->PSSetShaderResources(0, 1, &srv);

    m_context->Draw(6, 0);

    // Unbind texture
    ID3D11ShaderResourceView* nullSRV = nullptr;
    m_context->PSSetShaderResources(0, 1, &nullSRV);
}

void Renderer::UpdateTextTexture(const std::string& text, bool rightAlign) {
    if (!m_textTexture) return;

    IDXGISurface1* pSurface = nullptr;
    m_textTexture->QueryInterface(__uuidof(IDXGISurface1), (void**)&pSurface);
    
    if (pSurface) {
        HDC hdc;
        pSurface->GetDC(FALSE, &hdc);

        // 1. Clear background to BLACK (Transparent in our shader logic)
        RECT fullRect = {0, 0, 1024, 1024};
        HBRUSH hBlackBrush = CreateSolidBrush(RGB(0, 0, 0));
        FillRect(hdc, &fullRect, hBlackBrush);
        DeleteObject(hBlackBrush);

        // 2. Setup Font (slightly smaller to fit more text)
        int fontHeight = 48;
        HFONT hFont = CreateFont(fontHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Comic Sans MS");
        SelectObject(hdc, hFont);

        // 3. Measure Text
        RECT textRect = {0, 0, 1024, 1024};
        DrawText(hdc, text.c_str(), -1, &textRect, DT_CALCRECT | DT_WORDBREAK);
        int textHeight = textRect.bottom - textRect.top;

        // Long overlays (help plus the vis key list) get a smaller font instead of being clipped
        if (textHeight > 1004) {
            fontHeight = (int)(fontHeight * 1004.0f / (float)textHeight);
            if (fontHeight < 16) fontHeight = 16;
            HFONT hBigFont = hFont;
            hFont = CreateFont(fontHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Comic Sans MS");
            SelectObject(hdc, hFont);
            DeleteObject(hBigFont);
            textRect = {0, 0, 1024, 1024};
            DrawText(hdc, text.c_str(), -1, &textRect, DT_CALCRECT | DT_WORDBREAK);
        }
        
        // 4. Calculate Box Size (25% wider and taller to ensure no cutoff)
        int textWidth = textRect.right - textRect.left;
        textHeight = textRect.bottom - textRect.top;
        int boxWidth = (int)(textWidth * 1.25f);
        int boxHeight = (int)(textHeight * 1.25f);
        
        // Ensure box doesn't exceed texture bounds
        if (boxWidth > 1004) boxWidth = 1004;  // Leave 20px total padding
        if (boxHeight > 1004) boxHeight = 1004;
        
        // 5. Position Box
        RECT boxRect;
        if (rightAlign) {
            boxRect.right = 1024 - 10; // 10px padding from edge
            boxRect.left = boxRect.right - boxWidth;
        } else {
            boxRect.left = 10;
            boxRect.right = boxRect.left + boxWidth;
        }
        boxRect.top = 10;
        boxRect.bottom = boxRect.top + boxHeight;

        // 6. Draw Tinted Box
        // Using RGB(40,40,40) creates a dark semi-transparent box with the current shader
        HBRUSH hBoxBrush = CreateSolidBrush(RGB(40, 40, 40)); 
        FillRect(hdc, &boxRect, hBoxBrush);
        DeleteObject(hBoxBrush);

        // 7. Draw Text Centered in Box
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));
        
        // Adjust rect for text drawing to be centered
        // DrawText with DT_VCENTER only works for single line, so we manually offset
        int paddingX = (boxWidth - textWidth) / 2;
        int paddingY = (boxHeight - textHeight) / 2;
        RECT drawRect = boxRect;
        drawRect.left += paddingX;
        drawRect.top += paddingY;
        
        DrawText(hdc, text.c_str(), -1, &drawRect, DT_LEFT | DT_TOP | DT_WORDBREAK);
        
        DeleteObject(hFont);
        pSurface->ReleaseDC(nullptr);
        pSurface->Release();
    }
}

void Renderer::RenderOSD() {
    // Help, info and the disable menu share the clock's corner, so the clock waits until they close
    if (!m_showHelp && !m_showInfo && !m_showDisableMenu) {
        if (m_showClock) RenderClock();
        return;
    }

    std::string osdText;
    bool rightAlign = false;

    if (m_showDisableMenu) {
        osdText = "VISUALIZATION MENU:\n\n";
        osdText += "Press number to toggle:\n\n";
        
        for (int i = 0; i < Config::VIS_COUNT; i++) {
            osdText += std::to_string(i + 1) + ": " + GetVisualizationName(i);
            osdText += (m_config.visEnabled[i] ? " [ENABLED]\n" : " [DISABLED]\n");
        }
        
        osdText += "\nF4: Close Menu\n";
        osdText += "CTRL+D: Reset All Settings";
    } else if (m_showHelp) {
        osdText = "HELP (MAIN CONTROLS):\n\n"
                  "F1: Toggle Help\n"
                  "F2: Toggle Info (Vis Settings)\n"
                  "F3: Toggle Clock\n"
                  "F4: Disable Menu\n"
                  "F5: Random Vis\n"
                  "F6: Toggle Background\n"
                  "F7/F8: Prev/Next Background\n"
                  "F9: Random Background\n"
                  "F11: Toggle Fullscreen\n"
                  "F12: Screenshot to Clipboard\n"
                  "CTRL+D: Reset All Settings\n"
                  "1-6: Jump to Vis\n"
                  "Left/Right: Change Vis\n"
                  "ESC: Quit";

        // Each visualization supplies its own key list (blank line, then the vis controls)
        int visIndex = (int)m_currentVis;
        if (visIndex >= 0 && visIndex < Config::VIS_COUNT && m_visualizations[visIndex]) {
            std::string visHelp = m_visualizations[visIndex]->GetHelpText();
            if (!visHelp.empty()) {
                osdText += "\n\nCurrent Vis (" + GetVisualizationName(visIndex) + "):\n";
                osdText += visHelp;
            }
        }
    } else if (m_showInfo) {
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "INFO: " << GetVisualizationName((int)m_currentVis) << "\n\n";
        ss << "FPS: " << m_fps << "\n";
        AudioData audioData = m_audioEngine.GetData();
        ss << "Audio Scale: " << audioData.Scale << "\n";
        ss << "Playing: " << (audioData.playing ? "Yes" : "No") << "\n\n";
        
        // Show visualization-specific settings and controls
        if (m_currentVis == Visualization::Spectrum) {
            ss << "SETTINGS:\n";
            ss << "Decay Rate: " << m_config.spectrumDecayRate << "\n";
            ss << "  -/=: Adjust Decay\n";
        } else if (m_currentVis == Visualization::LineFader) {
            ss << "SETTINGS:\n";
            ss << "Scroll Speed: " << m_config.lfScrollSpeed << "\n";
            ss << "  -/=: Adjust Speed\n";
            ss << "Fade: " << (int)(m_config.lfFadeStep * 100.0f + 0.5f) << "% per line\n";
            ss << "  ,/.: Adjust Fade\n";
            const char* mirrorModes[] = {"None", "Bass at Edges", "Bass in Center"};
            ss << "Mirror: " << mirrorModes[m_config.lfMirrorMode] << "\n";
            ss << "  M: Cycle Mirror\n";
            ss << "Gradient: " << m_gradients.GetName(m_config.lfGradient) << "\n";
            ss << "  G: Cycle Gradient\n";
            const char* gradientStyles[] = {"Across Line", "Solid Colour Cycle"};
            ss << "Style: " << gradientStyles[(m_config.lfGradientStyle == 1) ? 1 : 0] << "\n";
            ss << "  S: Cycle Style\n";
        } else if (m_currentVis == Visualization::Spectrum2) {
            ss << "SETTINGS:\n";
            ss << "Decay Rate: " << m_config.s2DecayRate << "\n";
            ss << "  -/=: Adjust Decay\n";
            const char* mirrorModes[] = {"None", "Bass at Edges", "Bass in Center"};
            ss << "Mirror: " << mirrorModes[m_config.s2MirrorMode] << "\n";
            ss << "  M: Cycle Mirror\n";
        } else if (m_currentVis == Visualization::Circle) {
            ss << "SETTINGS:\n";
            ss << "Rotation: " << m_config.circleRotationSpeed << "\n";
            ss << "  K/L: Adjust Rotation\n";
            ss << "Fade: " << m_config.circleFadeRate << "%\n";
            ss << "  ,/.: Adjust Fade\n";
            ss << "Zoom: " << m_config.circleZoomRate << "%\n";
            ss << "  -/=: Adjust Zoom\n";
            ss << "Blur: " << m_config.circleBlurRate << "%\n";
            ss << "  ;/': Adjust Blur\n";
            const char* peakModes[] = {"Inside", "Outside", "Both"};
            ss << "Peak: " << peakModes[m_config.circlePeakMode] << "\n";
            ss << "  M: Toggle Peak\n";
            ss << "Zoom Dir: " << (m_config.circleZoomOut ? "Out" : "In") << "\n";
            ss << "  Z: Toggle Direction\n";
            ss << "Fill: " << (m_config.circleFillMode ? "On" : "Off") << "\n";
            ss << "  P: Toggle Fill\n";
            const bool circleHasGradient = m_config.circleGradient >= 0 && m_config.circleGradient < m_gradients.GetCount();
            ss << "Gradient: " << (circleHasGradient ? m_gradients.GetGradients()[m_config.circleGradient].name : std::string("Rainbow")) << "\n";
            ss << "  G: Cycle Gradient\n";
            ss << "Cycle: " << m_config.circleGradientCycle << "s\n";
            ss << "  [/]: Adjust Cycle\n";
        } else if (m_currentVis == Visualization::OutRun) {
            ss << "SETTINGS:\n";
            ss << "Scroll Speed: " << (int)m_config.orSpeed << "%\n";
            ss << "  -/=: Adjust Speed\n";
            ss << "Mode: " << (m_config.orDayMode ? "Day" : "Night") << "\n";
            ss << "  V: Toggle Day/Night\n";
            ss << "Log Scaling: " << m_config.orLogPercent << "%\n";
            ss << "  S: Cycle Scaling\n";
            ss << "Camera Height: " << m_config.orCamHeight << "\n";
            ss << "  Up/Down: Adjust\n";
            ss << "Camera Tilt: " << m_config.orCamTilt << " deg\n";
            ss << "  Q/A: Look Up/Down\n";
            const char* balanceModes[] = {"None", "Tilt", "Perceived Loudness"};
            int balance = m_config.orSpectrumBalance;
            if (balance < 0 || balance > 2) balance = 1;
            ss << "Balance: " << balanceModes[balance] << "\n";
            ss << "  Z: Cycle Balance\n";
        } else if (m_currentVis == Visualization::LineRacer) {
            ss << "SETTINGS:\n";
            ss << "Scroll Speed: " << (int)m_config.lrSpeed << "%\n";
            ss << "  -/=: Adjust Speed\n";
            ss << "  R: Sky Respawn\n";
            ss << "  Space: Jump\n";
        }
        osdText = ss.str();
    }

    if (!m_showDisableMenu) {
        // Help and info use the clock's glow look at 75% of the clock font
        if (osdText != m_glowText && m_glowTimer >= OSD_REBUILD_INTERVAL) {
            UpdateGlowTexture(osdText, OSD_FONT_SCALE, false, m_glowTexture, m_glowSRV, m_glowWidth, m_glowHeight, m_glowText);
            m_glowTimer = 0.0f;
        }
        DrawGlowQuad(m_glowSRV, m_glowWidth, m_glowHeight);
        return;
    }

    // The disable menu keeps the tinted box
    UpdateTextTexture(osdText, rightAlign);

    // Render Quad with Text Texture
    std::vector<Vertex> vertices;
    float w = 0.8f; // Width relative to screen
    float h = 0.8f; // Height relative to screen
    float padding = 0.05f;
    float x = 1.0f - w - padding; // Top Right
    float y = 1.0f - padding;

    XMFLOAT4 color = {1.0f, 1.0f, 1.0f, 1.0f};
    
    vertices.push_back({ {x, y, 0.0f}, color, {0.0f, 0.0f} });
    vertices.push_back({ {x + w, y, 0.0f}, color, {1.0f, 0.0f} });
    vertices.push_back({ {x, y - h, 0.0f}, color, {0.0f, 1.0f} });

    vertices.push_back({ {x + w, y, 0.0f}, color, {1.0f, 0.0f} });
    vertices.push_back({ {x + w, y - h, 0.0f}, color, {1.0f, 1.0f} });
    vertices.push_back({ {x, y - h, 0.0f}, color, {0.0f, 1.0f} });

    D3D11_MAPPED_SUBRESOURCE ms;
    m_context->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, vertices.data(), vertices.size() * sizeof(Vertex));
    m_context->Unmap(m_vertexBuffer, 0);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);
    m_context->IASetInputLayout(m_inputLayout);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_vertexShader, NULL, 0);
    m_context->PSSetShader(m_pixelShader, NULL, 0);
    m_context->PSSetShaderResources(0, 1, &m_textSRV);

    m_context->Draw(vertices.size(), 0);
    
    // Unbind SRV to allow update next frame
    ID3D11ShaderResourceView* nullSRV = nullptr;
    m_context->PSSetShaderResources(0, 1, &nullSRV);
}

void Renderer::ScanBackgrounds() {
    namespace fs = std::filesystem;
    m_backgroundFiles.clear();
    std::string bgPath = "Backgrounds";
    
    if (!fs::exists(bgPath)) return;

    for (const auto& entry : fs::directory_iterator(bgPath)) {
        if (entry.is_regular_file()) {
            m_backgroundFiles.push_back(entry.path().wstring());
        }
    }
}

void Renderer::LoadBackground(int index) {
    if (m_backgroundFiles.empty()) return;
    if (index < 0 || index >= m_backgroundFiles.size()) return;

    m_currentBgIndex = index;
    std::wstring selectedFile = m_backgroundFiles[index];
    m_currentBgPath = selectedFile;

    // Load with GDI+
    Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromFile(selectedFile.c_str());
    if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
        delete bitmap;
        return;
    }

    Gdiplus::BitmapData bitmapData;
    Gdiplus::Rect rect(0, 0, bitmap->GetWidth(), bitmap->GetHeight());
    
    // Lock bits
    if (bitmap->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bitmapData) == Gdiplus::Ok) {
        
        // Release old texture
        if (m_backgroundSRV) { m_backgroundSRV->Release(); m_backgroundSRV = nullptr; }
        if (m_backgroundTexture) { m_backgroundTexture->Release(); m_backgroundTexture = nullptr; }

        // Create D3D Texture
        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = bitmap->GetWidth();
        desc.Height = bitmap->GetHeight();
        
        m_bgAspectRatio = (float)desc.Width / (float)desc.Height;

        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM; // GDI+ uses BGRA
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;

        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = bitmapData.Scan0;
        initData.SysMemPitch = bitmapData.Stride;

        HRESULT hr = m_device->CreateTexture2D(&desc, &initData, &m_backgroundTexture);
        if (SUCCEEDED(hr)) {
            hr = m_device->CreateShaderResourceView(m_backgroundTexture, NULL, &m_backgroundSRV);
        }

        bitmap->UnlockBits(&bitmapData);
    }
    delete bitmap;
}

void Renderer::LoadRandomBackground() {
    if (m_backgroundFiles.empty()) ScanBackgrounds();
    if (m_backgroundFiles.empty()) return;

    static std::random_device rd;
    static std::mt19937 gen(rd());
    
    int newIndex = -1;
    int attempts = 0;
    do {
        std::uniform_int_distribution<> dis(0, m_backgroundFiles.size() - 1);
        newIndex = dis(gen);
        attempts++;
    } while (newIndex == m_currentBgIndex && m_backgroundFiles.size() > 1 && attempts < 10);

    LoadBackground(newIndex);
}

void Renderer::HandleInput(WPARAM key) {
    // First, try delegating to current visualization
    int visIndex = (int)m_currentVis;
    if (visIndex >= 0 && visIndex < Config::VIS_COUNT && m_visualizations[visIndex]) {
        m_visualizations[visIndex]->HandleInput(key);
        // If visualization handled it, we might need to save config
        SaveStateToConfig();
    }
    
    bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;

    // Handle global/renderer-specific keys
    if (key == VK_F1) {
        m_showHelp = !m_showHelp;
        if (m_showHelp) {
            m_showInfo = false;
            m_showDisableMenu = false;
        }
    } else if (key == VK_F2) {
        m_showInfo = !m_showInfo;
        if (m_showInfo) { m_showHelp = false; m_showDisableMenu = false; }
    } else if (key == VK_F3) {
        m_showClock = !m_showClock;
        if (m_showClock) { m_showHelp = false; m_showInfo = false; m_showDisableMenu = false; }
        SaveStateToConfig();
    } else if (key == VK_F4) {
        m_showDisableMenu = !m_showDisableMenu;
        if (m_showDisableMenu) { m_showHelp = false; m_showInfo = false; }
    } else if (key == 'D' && ctrlDown) {
        // CTRL+D: reset all settings to defaults
        ResetToDefaults();
        m_showDisableMenu = false;
        m_showHelp = false;
        m_showInfo = false;
        m_showClock = false;
    } else if (key == VK_F11) {
        m_isFullscreen = !m_isFullscreen;
        m_swapChain->SetFullscreenState(m_isFullscreen, NULL);
        SaveStateToConfig();
    } else if (key == VK_F12) {
        // Grabbed at the end of Render, before Present, so the frame is complete
        m_screenshotRequested = true;
    } else if (key == VK_F6) {
        // Toggle the background on/off, keeping the loaded image
        m_showBackground = !m_showBackground;
        SaveStateToConfig();
    } else if (key == VK_F9) {
        // Always load new background, ensure it's shown
        m_showBackground = true;
        LoadRandomBackground();
        SaveStateToConfig();
    } else if (key == VK_F7) {
        // Previous background
        m_showBackground = true;
        if (m_backgroundFiles.empty()) ScanBackgrounds();
        if (!m_backgroundFiles.empty()) {
            m_currentBgIndex--;
            if (m_currentBgIndex < 0) m_currentBgIndex = m_backgroundFiles.size() - 1;
            LoadBackground(m_currentBgIndex);
            SaveStateToConfig();
        }
    } else if (key == VK_F8) {
        // Next background
        m_showBackground = true;
        if (m_backgroundFiles.empty()) ScanBackgrounds();
        if (!m_backgroundFiles.empty()) {
            m_currentBgIndex++;
            if (m_currentBgIndex >= m_backgroundFiles.size()) m_currentBgIndex = 0;
            LoadBackground(m_currentBgIndex);
            SaveStateToConfig();
        }
    } else if (key == VK_LEFT) {
        if (m_showDisableMenu) {
            // Disable menu is showing, don't change vis
        } else {
            int nextVis = GetNextEnabledVis((int)m_currentVis, false);
            m_currentVis = (Visualization)nextVis;
            SaveStateToConfig();
        }
    } else if (key == VK_RIGHT) {
        if (m_showDisableMenu) {
            // Disable menu is showing, don't change vis
        } else {
            int nextVis = GetNextEnabledVis((int)m_currentVis, true);
            m_currentVis = (Visualization)nextVis;
            SaveStateToConfig();
        }
    } else if (key >= '1' && key < '1' + Config::VIS_COUNT) {
        int index = (int)(key - '1');
        if (m_showDisableMenu) {
            // Toggle enabled/disabled
            m_config.visEnabled[index] = !m_config.visEnabled[index];
            m_config.isDirty = true;
        } else {
            if (m_config.visEnabled[index]) {
                m_currentVis = (Visualization)index;
                SaveStateToConfig();
            }
        }
    } else if (key == VK_F5) {
        if (m_showDisableMenu) {
            // Disable menu is showing, don't do random
        } else {
            // Random enabled visualization
            std::vector<int> enabledVis;
            for (int i = 0; i < Config::VIS_COUNT; i++) {
                if (m_config.visEnabled[i]) enabledVis.push_back(i);
            }
            if (!enabledVis.empty()) {
                int randomIndex = rand() % enabledVis.size();
                m_currentVis = (Visualization)enabledVis[randomIndex];
                SaveStateToConfig();
            }
        }
    } else if (key >= '0' && key <= '9') {
        // TODO: Switch to visualization index
    } else if (key == VK_ESCAPE) {
        PostQuitMessage(0);
    }
}

std::string Renderer::GetVisualizationName(int vis) {
    switch (vis) {
        case 0: return "Spectrum";
        case 1: return "LineFader";
        case 2: return "Spectrum2";
        case 3: return "Circle";
        case 4: return "OutRun";
        case 5: return "LineRacer";
        default: return "Unknown";
    }
}

int Renderer::GetNextEnabledVis(int currentVis, bool forward) {
    int numVis = Config::VIS_COUNT;
    int nextVis = currentVis;
    int attempts = 0;
    
    do {
        if (forward) {
            nextVis++;
            if (nextVis >= numVis) nextVis = 0;
        } else {
            nextVis--;
            if (nextVis < 0) nextVis = numVis - 1;
        }
        
        attempts++;
        if (attempts >= numVis) {
            // All disabled, stay on current
            return currentVis;
        }
    } while (!m_config.visEnabled[nextVis]);
    
    return nextVis;
}

void Renderer::LoadConfigIntoState() {
    m_useNormalized = m_config.useNormalized;
    m_isFullscreen = m_config.isFullscreen;
    // Apply the window mode now; Initialize() has to re-apply it because the window is not shown yet there
    if (m_swapChain && IsWindowVisible(m_hwnd)) {
        m_swapChain->SetFullscreenState(m_isFullscreen, NULL);
    }
    m_showBackground = m_config.showBackground;
    m_showClock = m_config.clockEnabled;
    m_currentBgIndex = m_config.currentBgIndex;
    m_currentBgPath = m_config.currentBgPath;
    m_currentVis = (Visualization)m_config.currentVis;
    
    // Load visualization states
    for (int i = 0; i < Config::VIS_COUNT; i++) {
        if (m_visualizations[i]) {
            m_visualizations[i]->LoadState(m_config, i);
        }
    }
    
    // Reload background if one was set
    if (m_showBackground && m_currentBgIndex >= 0) {
        if (m_backgroundFiles.empty()) ScanBackgrounds();
        if (m_currentBgIndex < m_backgroundFiles.size()) {
            LoadBackground(m_currentBgIndex);
        }
    }
}

void Renderer::SaveStateToConfig() {
    m_config.useNormalized = m_useNormalized;
    m_config.isFullscreen = m_isFullscreen;
    m_config.showBackground = m_showBackground;
    m_config.clockEnabled = m_showClock;
    m_config.currentBgIndex = m_currentBgIndex;
    m_config.currentBgPath = m_currentBgPath;
    m_config.currentVis = (int)m_currentVis;
    
    // Save visualization states
    for (int i = 0; i < Config::VIS_COUNT; i++) {
        if (m_visualizations[i]) {
            m_visualizations[i]->SaveState(m_config, i);
        }
    }
    
    m_config.isDirty = true;
}

void Renderer::ResetToDefaults() {
    m_config.Reset();
    LoadConfigIntoState();
    
    // Reset all visualizations to defaults
    for (int i = 0; i < Config::VIS_COUNT; i++) {
        if (m_visualizations[i]) {
            m_visualizations[i]->ResetToDefaults();
        }
    }
    
    std::cout << "All settings reset to defaults" << std::endl;
}

void Renderer::RenderClock() {
    time_t now = time(0);
    tm* ltm = localtime(&now);
    
    std::stringstream ss;
    ss << std::setfill('0') << std::setw(2) << ltm->tm_hour << ":"
       << std::setfill('0') << std::setw(2) << ltm->tm_min << ":"
       << std::setfill('0') << std::setw(2) << ltm->tm_sec << "\n";
       
    char buffer[80];
    strftime(buffer, 80, "%d/%m/%Y", ltm);
    ss << buffer;
    ss << "\n";
    
    char dayBuffer[80];
    strftime(dayBuffer, 80, "%A", ltm);
    ss << dayBuffer;
    
    std::string clockText = ss.str();
    if (clockText != m_clockText) {
        UpdateGlowTexture(clockText, CLOCK_FONT_SCALE, true, m_clockTexture, m_clockSRV, m_clockWidth, m_clockHeight, m_clockText);
    }
    DrawGlowQuad(m_clockSRV, m_clockWidth, m_clockHeight);
}

void Renderer::SaveSnapshot(const std::string& filename) {
    // Get backbuffer texture
    ID3D11Texture2D* backBuffer = nullptr;
    HRESULT hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer);
    if (FAILED(hr)) {
        std::cerr << "Failed to get backbuffer for snapshot" << std::endl;
        return;
    }

    // Get backbuffer description
    D3D11_TEXTURE2D_DESC backBufferDesc;
    backBuffer->GetDesc(&backBufferDesc);

    // Create staging texture for CPU readback
    D3D11_TEXTURE2D_DESC stagingDesc = backBufferDesc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stagingDesc.MiscFlags = 0;

    ID3D11Texture2D* stagingTexture = nullptr;
    hr = m_device->CreateTexture2D(&stagingDesc, nullptr, &stagingTexture);
    if (FAILED(hr)) {
        std::cerr << "Failed to create staging texture for snapshot" << std::endl;
        backBuffer->Release();
        return;
    }

    // Copy backbuffer to staging texture
    m_context->CopyResource(stagingTexture, backBuffer);

    // Map the staging texture
    D3D11_MAPPED_SUBRESOURCE mapped;
    hr = m_context->Map(stagingTexture, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        std::cerr << "Failed to map staging texture for snapshot" << std::endl;
        stagingTexture->Release();
        backBuffer->Release();
        return;
    }

    // Create GDI+ bitmap
    Gdiplus::Bitmap* bitmap = new Gdiplus::Bitmap(backBufferDesc.Width, backBufferDesc.Height, PixelFormat32bppARGB);

    // Copy pixel data
    Gdiplus::BitmapData bitmapData;
    Gdiplus::Rect rect(0, 0, backBufferDesc.Width, backBufferDesc.Height);
    bitmap->LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bitmapData);

    BYTE* source = (BYTE*)mapped.pData;
    BYTE* dest = (BYTE*)bitmapData.Scan0;

    for (UINT y = 0; y < backBufferDesc.Height; y++) {
        const BYTE* src = source + y * mapped.RowPitch;
        BYTE* dst = dest + y * bitmapData.Stride;
        // The backbuffer is RGBA but GDI+ expects BGRA. Alpha is forced opaque to match the screen.
        for (UINT x = 0; x < backBufferDesc.Width; x++, src += 4, dst += 4) {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;
        }
    }

    bitmap->UnlockBits(&bitmapData);

    // Unmap staging texture
    m_context->Unmap(stagingTexture, 0);

    // Get PNG encoder CLSID
    CLSID pngClsid;
    UINT num = 0;
    UINT size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    Gdiplus::ImageCodecInfo* pImageCodecInfo = (Gdiplus::ImageCodecInfo*)(malloc(size));
    Gdiplus::GetImageEncoders(num, size, pImageCodecInfo);

    bool found = false;
    for (UINT i = 0; i < num; i++) {
        if (wcscmp(pImageCodecInfo[i].MimeType, L"image/png") == 0) {
            pngClsid = pImageCodecInfo[i].Clsid;
            found = true;
            break;
        }
    }
    free(pImageCodecInfo);

    if (!found) {
        std::cerr << "PNG encoder not found" << std::endl;
        delete bitmap;
        stagingTexture->Release();
        backBuffer->Release();
        return;
    }

    // Convert filename to wide string
    std::wstring wFilename(filename.begin(), filename.end());

    // Save to PNG
    Gdiplus::Status status = bitmap->Save(wFilename.c_str(), &pngClsid, nullptr);
    if (status != Gdiplus::Ok) {
        std::cerr << "Failed to save snapshot to " << filename << std::endl;
    } else {
        std::cout << "Snapshot saved to " << filename << std::endl;
    }

    // Cleanup
    delete bitmap;
    stagingTexture->Release();
    backBuffer->Release();
}

// F12: copies the current frame to the clipboard as a CF_DIB bitmap
void Renderer::CopyScreenshotToClipboard() {
    // Get backbuffer texture
    ID3D11Texture2D* backBuffer = nullptr;
    HRESULT hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer);
    if (FAILED(hr)) {
        std::cerr << "Failed to get backbuffer for clipboard screenshot" << std::endl;
        return;
    }

    // Get backbuffer description
    D3D11_TEXTURE2D_DESC backBufferDesc;
    backBuffer->GetDesc(&backBufferDesc);

    // Create staging texture for CPU readback
    D3D11_TEXTURE2D_DESC stagingDesc = backBufferDesc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stagingDesc.MiscFlags = 0;

    ID3D11Texture2D* stagingTexture = nullptr;
    hr = m_device->CreateTexture2D(&stagingDesc, nullptr, &stagingTexture);
    if (FAILED(hr)) {
        std::cerr << "Failed to create staging texture for clipboard screenshot" << std::endl;
        backBuffer->Release();
        return;
    }

    // Copy backbuffer to staging texture
    m_context->CopyResource(stagingTexture, backBuffer);

    // Map the staging texture
    D3D11_MAPPED_SUBRESOURCE mapped;
    hr = m_context->Map(stagingTexture, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        std::cerr << "Failed to map staging texture for clipboard screenshot" << std::endl;
        stagingTexture->Release();
        backBuffer->Release();
        return;
    }

    // Build a CF_DIB: BITMAPINFOHEADER then 32bpp BGRA pixels
    const UINT width = backBufferDesc.Width;
    const UINT height = backBufferDesc.Height;
    const SIZE_T imageBytes = (SIZE_T)width * height * 4;

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + imageBytes);
    if (!hMem) {
        std::cerr << "Failed to allocate clipboard image" << std::endl;
        m_context->Unmap(stagingTexture, 0);
        stagingTexture->Release();
        backBuffer->Release();
        return;
    }

    BITMAPINFOHEADER* header = (BITMAPINFOHEADER*)GlobalLock(hMem);
    if (!header) {
        std::cerr << "Failed to lock clipboard image" << std::endl;
        GlobalFree(hMem);
        m_context->Unmap(stagingTexture, 0);
        stagingTexture->Release();
        backBuffer->Release();
        return;
    }

    header->biSize = sizeof(BITMAPINFOHEADER);
    header->biWidth = (LONG)width;
    header->biHeight = (LONG)height;  // Positive height = bottom-up rows, what CF_DIB consumers expect
    header->biPlanes = 1;
    header->biBitCount = 32;
    header->biCompression = BI_RGB;
    header->biSizeImage = (DWORD)imageBytes;
    header->biXPelsPerMeter = 0;
    header->biYPelsPerMeter = 0;
    header->biClrUsed = 0;
    header->biClrImportant = 0;

    BYTE* dest = (BYTE*)header + sizeof(BITMAPINFOHEADER);
    const BYTE* source = (const BYTE*)mapped.pData;
    for (UINT y = 0; y < height; y++) {
        const BYTE* src = source + (SIZE_T)(height - 1 - y) * mapped.RowPitch;
        BYTE* dst = dest + (SIZE_T)y * width * 4;
        // The backbuffer is RGBA and the DIB wants BGRA. Alpha is forced opaque to match the screen.
        for (UINT x = 0; x < width; x++, src += 4, dst += 4) {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;
        }
    }
    GlobalUnlock(hMem);

    // Unmap staging texture
    m_context->Unmap(stagingTexture, 0);
    stagingTexture->Release();
    backBuffer->Release();

    // Hand the bitmap to the clipboard. Once SetClipboardData succeeds Windows owns the memory.
    if (!OpenClipboard(m_hwnd)) {
        std::cerr << "Failed to open clipboard" << std::endl;
        GlobalFree(hMem);
        return;
    }
    EmptyClipboard();
    if (SetClipboardData(CF_DIB, hMem)) {
        std::cout << "Screenshot copied to clipboard (" << width << "x" << height << ")" << std::endl;
    } else {
        std::cerr << "Failed to set clipboard data" << std::endl;
        GlobalFree(hMem);
    }
    CloseClipboard();
}
