#pragma once

#include "config.hpp"
#include "vad.hpp"
#include "extractor.hpp"
#include "model.hpp"

#include <memory>
#include <optional>
#include <vector>
#include <string>
#include <thread>
#include <mutex>

class ASRPipeline {
    std::shared_ptr<const Config> _config;
    Model _model;
    std::shared_ptr<VDA> _vad;
    Decoder _decoder;
    mutable std::mutex _mutex;

public:
    explicit ASRPipeline(std::shared_ptr<const Config> config)
    : _config(std::move(config))
    , _model(_config)
    , _vad(std::make_shared<VDA>(_config))
    , _decoder(FeatureExtractor(_config), _vad, &_model){}

    ASRPipeline(const ASRPipeline&) = delete;
    ASRPipeline& operator=(const ASRPipeline&) = delete;
    ASRPipeline(ASRPipeline&& other) noexcept = delete;
    ASRPipeline& operator=(ASRPipeline&& other) noexcept = delete;

    std::optional<std::string> Process(const std::vector<float>& audio) {
        std::lock_guard<std::mutex> lock(_mutex);
        return _decoder.Decode(audio);
    }

    [[nodiscard]]
    int SampleRate() const noexcept {return _config->SampleRate;}
    std::string Language() const noexcept {return _config->Language;}
};