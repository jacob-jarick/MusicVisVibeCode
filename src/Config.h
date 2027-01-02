#pragma once
#include <string>
#include <vector>
#include <windows.h>
#include <shlobj.h>

class Config {
public:
    Config();
    
    // Main settings
    bool useNormalized = true;
    bool isFullscreen = false;
    bool showBackground = false;
    bool clockEnabled = false;
    std::wstring currentBgName;  // File name in Backgrounds/, empty until one has been picked
    
    // Visualization states
    static constexpr int VIS_COUNT = 6;
    int currentVis = 0;  // 0=Spectrum, 1=LineFader, 2=Spectrum2, 3=Circle, 4=OutRun, 5=LineRacer
    std::vector<bool> visEnabled;  // Track which visualizations are enabled
    
    // Spectrum settings
    float spectrumDecayRate = 5.0f;
    
    // LineFader settings
    int lfScrollSpeed = 5;
    float lfFadeStep = 0.10f;  // Extra transparency per line (0.02-0.25): 0.10 = 10 lines
    int lfStereoLayout = 2;  // 0=HighLow|HighLow, 1=HighLow|LowHigh, 2=LowHigh|HighLow (default)
    int lfWeighting = 0;     // 0=Volume Adjusted (default), 1=As Heard, 2=Treble Lifted
    int lfGradient = -1;   // -1=Plain White (default), 0..N-1 = index into gradients.json
    int lfGradientStyle = 0;  // 0=Across Line (default), 1=Solid Colour Cycle
    
    // Spectrum2 settings
    float s2DecayRate = 5.0f;
    int s2StereoLayout = 2;  // As lfStereoLayout
    
    // Circle settings
    float circleRotationSpeed = 0.1f;  // Rotation speed in degrees per frame
    float circleFadeRate = 1.0f;       // Fade percentage (0-5%)
    float circleZoomRate = 1.0f;       // Zoom percentage (0-5%)
    float circleBlurRate = 1.0f;       // Blur percentage (0-10%)
    int circlePeakMode = 0;            // 0=Inside, 1=Outside, 2=Both
    bool circleZoomOut = false;        // false = zoom in, true = zoom out
    bool circleFillMode = false;       // false = line only, true = filled
    int circleGradient = -1;           // -1=Rainbow (default), 0..N-1 = index into gradients.json
    float circleGradientCycle = 5.0f;  // Seconds for one full colour cycle (0.2-5.0)

    // OutRun settings
    float orSpeed = 100.0f;
    bool orDayMode = true;
    int orLogPercent = 100;
    float orCamHeight = 1.5f;
    int orCamTilt = 0;
    int orSpectrumBalance = 1;  // 0=None, 1=Tilt (default), 2=Perceived Loudness

    // LineRacer settings
    float lrSpeed = 100.0f;
    
    // Config management
    bool Load();
    bool Save();
    void Reset();
    std::wstring GetConfigPath();
    
    // Track if config has changed
    bool isDirty = false;
    float timeSinceLastSave = 0.0f;
    
private:
    std::wstring m_configPath;
    void EnsureConfigDirectory();
};
