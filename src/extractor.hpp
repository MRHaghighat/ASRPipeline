#pragma once

#include "config.hpp"

#include <complex>
#include <memory>
#include <vector>
#include <string>

class FeatureExtractor {
        std::shared_ptr<const Config> _config;
        static constexpr size_t n_mel = 80;

    public:
        explicit FeatureExtractor(std::shared_ptr<const Config> config)
            :_config(std::move(config)) {
            if (!_config)
                throw std::invalid_argument("FeatureExtractor: Config is nullptr");
        }

        std::vector<float> Extract(const std::vector<float>& audio) const {
            if (audio.empty()) return {};
            size_t frames = std::max(audio.size() / 160, size_t{1});
            std::vector<float> features(n_mel * frames);
            for (size_t i = 0; i < features.size(); ++i) {
                size_t idx = (i * audio.size()) / features.size();
                features[i] = std::log(1.0f + std::abs(audio[idx]));
            }
            return features;
        }
    };