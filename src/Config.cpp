#include "Config.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>

Config::Config() {
    // All visualizations are enabled by default
    visEnabled.assign(VIS_COUNT, true);

    // Get config path
    WCHAR path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, path))) {
        m_configPath = std::wstring(path) + L"\\.musicvibecode\\config.txt";
    }
}

void Config::EnsureConfigDirectory() {
    WCHAR path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, path))) {
        std::wstring dirPath = std::wstring(path) + L"\\.musicvibecode";
        CreateDirectoryW(dirPath.c_str(), NULL);
    }
}

std::wstring Config::GetConfigPath() {
    return m_configPath;
}

bool Config::Load() {
    // Convert wstring to string for file operations
    std::string configPathStr(m_configPath.begin(), m_configPath.end());
    
    std::ifstream file(configPathStr);
    if (!file.is_open()) {
        std::wcout << L"Config file not found at: " << m_configPath << L", using defaults" << std::endl;
        return false;
    }
    
    std::string line;
    bool hasCyberValley = false;
    bool hasSpectrum2 = false;
    while (std::getline(file, line)) {
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') continue;
        
        // Parse key=value
        size_t pos = line.find('=');
        if (pos == std::string::npos) continue;
        
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        
        // Trim whitespace
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t") + 1);
        
        // Parse settings
        if (key == "isFullscreen") isFullscreen = (value == "1" || value == "true");
        else if (key == "showBackground") showBackground = (value == "1" || value == "true");
        else if (key == "clockEnabled") clockEnabled = (value == "1" || value == "true");
        else if (key == "currentBg") currentBgName = std::filesystem::u8path(value).wstring();
        else if (key == "currentVis") currentVis = std::stoi(value);
        else if (key == "spectrumDecayRate") spectrumDecayRate = std::stof(value);
        else if (key.rfind("cv2", 0) == 0) hasCyberValley = true;
        else if (key == "lfScrollSpeed") lfScrollSpeed = std::stoi(value);
        else if (key == "lfFadeStep") lfFadeStep = std::stof(value);
        else if (key == "lfStereoLayout") lfStereoLayout = std::stoi(value);
        else if (key == "lfWeighting") lfWeighting = std::stoi(value);
        else if (key == "lfGradient") lfGradient = std::stoi(value);
        else if (key == "lfGradientStyle") lfGradientStyle = std::stoi(value);
        else if (key == "spectrumStereoLayout") spectrumStereoLayout = std::stoi(value);
        else if (key == "spectrumGradient") spectrumGradient = std::stoi(value);
        else if (key == "spectrumStretchToBar") spectrumStretchToBar = (value == "1" || value == "true");
        // Written while Spectrum2 existed; these come after the old Spectrum's keys, so they win
        else if (key == "s2DecayRate") { spectrumDecayRate = std::stof(value); hasSpectrum2 = true; }
        else if (key == "s2StereoLayout") spectrumStereoLayout = std::stoi(value);
        else if (key == "circleRotationSpeed") circleRotationSpeed = std::stof(value);
        else if (key == "circleFadeRate") circleFadeRate = std::stof(value);
        else if (key == "circleZoomRate") circleZoomRate = std::stof(value);
        else if (key == "circleBlurRate") circleBlurRate = std::stof(value);
        else if (key == "circlePeakMode") circlePeakMode = std::stoi(value);
        else if (key == "circleZoomOut") circleZoomOut = (value == "1" || value == "true");
        else if (key == "circleFillMode") circleFillMode = (value == "1" || value == "true");
        else if (key == "circleGradient") circleGradient = std::stoi(value);
        else if (key == "circleGradientCycle") circleGradientCycle = std::stof(value);
        else if (key == "orSpeed") orSpeed = std::stof(value);
        else if (key == "orDayMode") orDayMode = (value == "1" || value == "true");
        else if (key == "orCamHeight") orCamHeight = std::stof(value);
        else if (key == "orCamTilt") orCamTilt = std::stoi(value);
        else if (key == "lrSpeed") lrSpeed = std::stof(value);
        else if (key == "visEnabled") {
            // Parse comma-separated list of 0/1
            visEnabled.clear();
            std::stringstream ss(value);
            std::string item;
            while (std::getline(ss, item, ',')) {
                visEnabled.push_back(item == "1" || item == "true");
            }
        }
    }

    // Configs written while CyberValley2 (index 1) existed need their indices shifted
    if (hasCyberValley) {
        if (visEnabled.size() > 1) visEnabled.erase(visEnabled.begin() + 1);
        if (currentVis == 1) currentVis = 4;  // OutRun replaces it
        else if (currentVis > 1) currentVis--;
    }
    // The first Spectrum (index 0) was removed and Spectrum2 took its name. Anyone on it gets the new one.
    if (hasSpectrum2) {
        if (!visEnabled.empty()) visEnabled.erase(visEnabled.begin());
        currentVis = (currentVis == 0) ? 1 : currentVis - 1;
    }
    // Older configs list fewer visualizations
    visEnabled.resize(VIS_COUNT, true);
    if (currentVis < 0 || currentVis >= VIS_COUNT) currentVis = 0;
    
    file.close();
    isDirty = false;
    std::cout << "Config loaded successfully" << std::endl;
    return true;
}

bool Config::Save() {
    EnsureConfigDirectory();
    
    // Convert wstring to string for file operations
    std::string configPathStr(m_configPath.begin(), m_configPath.end());
    
    std::ofstream file(configPathStr);
    if (!file.is_open()) {
        std::wcerr << L"Failed to save config to: " << m_configPath << std::endl;
        return false;
    }
    
    file << "# MusicVisVibeCode Configuration\n\n";
    
    file << "# Main Settings\n";
    file << "isFullscreen=" << (isFullscreen ? "1" : "0") << "\n";
    file << "showBackground=" << (showBackground ? "1" : "0") << "\n";
    file << "clockEnabled=" << (clockEnabled ? "1" : "0") << "\n";
    file << "currentBg=" << std::filesystem::path(currentBgName).u8string() << "\n";
    file << "\n";
    
    file << "# Visualization Settings\n";
    file << "currentVis=" << currentVis << "\n";
    file << "visEnabled=";
    for (size_t i = 0; i < visEnabled.size(); i++) {
        if (i > 0) file << ",";
        file << (visEnabled[i] ? "1" : "0");
    }
    file << "\n\n";
    
    file << "# Spectrum Settings\n";
    file << "spectrumDecayRate=" << spectrumDecayRate << "\n";
    file << "spectrumStereoLayout=" << spectrumStereoLayout << "\n";
    file << "spectrumGradient=" << spectrumGradient << "\n";
    file << "spectrumStretchToBar=" << (spectrumStretchToBar ? "1" : "0") << "\n\n";
    
    
    file << "# LineFader Settings\n";
    file << "lfScrollSpeed=" << lfScrollSpeed << "\n";
    file << "lfFadeStep=" << lfFadeStep << "\n";
    file << "lfStereoLayout=" << lfStereoLayout << "\n";
    file << "lfWeighting=" << lfWeighting << "\n";
    file << "lfGradient=" << lfGradient << "\n";
    file << "lfGradientStyle=" << lfGradientStyle << "\n\n";
    
    file << "# Circle Settings\n";
    file << "circleRotationSpeed=" << circleRotationSpeed << "\n";
    file << "circleFadeRate=" << circleFadeRate << "\n";
    file << "circleZoomRate=" << circleZoomRate << "\n";
    file << "circleBlurRate=" << circleBlurRate << "\n";
    file << "circlePeakMode=" << circlePeakMode << "\n";
    file << "circleZoomOut=" << (circleZoomOut ? "1" : "0") << "\n";
    file << "circleFillMode=" << (circleFillMode ? "1" : "0") << "\n";
    file << "circleGradient=" << circleGradient << "\n";
    file << "circleGradientCycle=" << circleGradientCycle << "\n\n";

    file << "# OutRun Settings\n";
    file << "orSpeed=" << orSpeed << "\n";
    file << "orDayMode=" << (orDayMode ? "1" : "0") << "\n";
    file << "orCamHeight=" << orCamHeight << "\n";
    file << "orCamTilt=" << orCamTilt << "\n\n";

    file << "# LineRacer Settings\n";
    file << "lrSpeed=" << lrSpeed << "\n";

    file.close();
    isDirty = false;
    std::cout << "Config saved successfully" << std::endl;
    return true;
}

void Config::Reset() {
    // Reset to defaults
    isFullscreen = false;
    showBackground = false;
    clockEnabled = false;
    currentBgName = L"";
    
    currentVis = 0;
    visEnabled.assign(VIS_COUNT, true);

    spectrumDecayRate = 5.0f;
    spectrumStereoLayout = 2;
    spectrumGradient = -1;
    spectrumStretchToBar = false;

    lfScrollSpeed = 5;
    lfFadeStep = 0.10f;
    lfStereoLayout = 2;
    lfWeighting = 0;
    lfGradient = -1;
    lfGradientStyle = 0;

    circleRotationSpeed = 0.1f;
    circleFadeRate = 1.0f;
    circleZoomRate = 1.0f;
    circleBlurRate = 1.0f;
    circlePeakMode = 0;
    circleZoomOut = false;
    circleFillMode = false;
    circleGradient = -1;
    circleGradientCycle = 5.0f;

    orSpeed = 100.0f;
    orDayMode = true;
    orCamHeight = 1.5f;
    orCamTilt = 0;

    lrSpeed = 100.0f;
    
    isDirty = true;
    std::cout << "Config reset to defaults" << std::endl;
}
