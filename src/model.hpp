#pragma once

#include "config.hpp"
#include "whisper.h"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

class Model {
	struct deleter {
		void operator()(whisper_context* context) const noexcept {
			if (context != nullptr) {
				whisper_free(context);
			}
		}
	};

	std::unique_ptr<whisper_context, deleter> context;
	std::shared_ptr<const Config> config;

public:
    explicit Model(std::shared_ptr<const Config> config_)
		: context(whisper_init_from_file(config_->Path.c_str()))
		, config(config_) {
		if (!context) {
			throw std::runtime_error(
				"Model: Failed to load model from " + std::string(config_->Path.c_str())
			);
		}
	}

	//Singlton
	Model(const Model&) = delete;
	Model& operator=(const Model&) = delete;
	Model(Model&&) = default;
	Model& operator=(Model&&) = default;

	bool Validate() const noexcept {
		return context != nullptr;
	}

    [[nodiscard]]
	std::string Transcribe(const std::vector<float>& audio) const {
		if (!context || audio.empty()) {
			return std::string();
		}

		float max_val = *std::max_element(audio.begin(), audio.end());
		float min_val = *std::min_element(audio.begin(), audio.end());
		float sum = 0.0f;
		for (float s : audio) sum += s * s;
		float rms = std::sqrt(sum / audio.size());

		whisper_full_params Parameters = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
		Parameters.language = config->Language.c_str();
		Parameters.n_threads = config->Threads;
		Parameters.translate = config->Translate;
		Parameters.print_special = false;
		Parameters.print_progress = false;
		Parameters.print_realtime = false;
		Parameters.print_timestamps = false;
		Parameters.no_context = true;

		//// beam search
		//whisper_full_params beam_params = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
		//Parameters.language = config->Language.c_str();
		//Parameters.n_threads = config->Threads;
		//Parameters.translate = config->Translate;
		//Parameters.print_special = false;
		//Parameters.print_progress = false;
		//Parameters.print_realtime = false;
		//Parameters.print_timestamps = false;
		//Parameters.no_context = true;

		//int ret = whisper_full(
		//	context.get(),
		//	beam_params,    // use beam search
		//	audio.data(),
		//	static_cast<int>(audio.size())
		//);

		std::string transcribe;
		int segments = whisper_full_n_segments(context.get());
		for (int i = 0; i < segments; ++i) {
		    const char* text = whisper_full_get_segment_text(context.get(), i);
		    if (text != nullptr) {
		        transcribe += text;
		    }
		}
		return transcribe;
	}
};