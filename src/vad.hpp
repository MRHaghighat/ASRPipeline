#pragma once

#include "config.hpp"

#include <complex>
#include <iostream>
#include <memory>
#include <optional>
#include <vector>

class VDA {
    std::shared_ptr<const Config> _config;
    // Use threshold from config for runtime tuning

public:
    explicit VDA(std::shared_ptr<const Config> config)
        : _config(std::move(config)) {
        if (!_config)
            std::invalid_argument("VDA: Config is nullptr");
    }

    bool isSpeech(const std::vector<float>& chunk) const {
        if (chunk.empty()) return false;
        float sum = 0.0f;
        for (const float s : chunk) { sum += s * s; }

        const float rms = std::sqrt(sum / chunk.size());
        const float threshold = _config ? _config->speech_threshold : 0.0f;
        return rms > threshold;
    }

    int SampleRate() const noexcept {return _config->SampleRate;}
};