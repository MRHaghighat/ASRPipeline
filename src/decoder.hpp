#pragma once

#include "vad.hpp"
#include "extractor.hpp"
#include "model.hpp"

#include <memory>
#include <optional>
#include <vector>
#include <string>

class Decoder {
        FeatureExtractor _extractor;
        std::weak_ptr<VDA> _vad;
        const Model* _model;

    public:
        explicit Decoder(FeatureExtractor extractor, std::weak_ptr<VDA> vad, const Model* model)
            : _extractor(std::move(extractor))
        , _vad(std::move(vad))
        , _model(model){
            if (!_model) throw std::invalid_argument("Decoder: Model is nullptr");
        }

        Decoder(const Decoder&) = delete;
        Decoder& operator=(const Decoder&) = delete;
        Decoder(Decoder&& other) noexcept = default;
        Decoder& operator=(Decoder&& other) noexcept = default;
        [[nodiscard]]
        std::optional<std::string> Decode(const std::vector<float>& audio) {

            auto vad = _vad.lock();
            if (!vad) {
                return std::nullopt;
            }

            bool speech = vad->isSpeech(audio);
            if (!speech) return std::nullopt;

            std::string text = _model->Transcribe(audio);

            if (text.empty()) return std::nullopt;

            auto start = text.find_first_not_of(" \t\n\r");
            if (start == std::string::npos) return std::nullopt;
            auto end = text.find_last_not_of(" \t\n\r");
            return text.substr(start, end - start + 1);
        }
    };