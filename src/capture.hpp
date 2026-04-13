#pragma once

#include "config.hpp"
#include <portaudio.h>

#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
#include <numeric>

class AudioCapture {
public:
    using AudioCallback = std::function<void(std::vector<float>)>;

private:
    std::shared_ptr<const Config> config_;
    PaStream* stream_ = nullptr;
    AudioCallback callback_;

    int actual_SampleRate   = 44100;
    int original_SampleRate = 48000;
    int target_SampleRate   = 16000;

    // Downsample factor: 48000 / 16000 = 3
    int resample_factor_ = 3;
    int chunk_samples_ = 0;

    std::vector<float> buffer_;
    std::mutex         buffer_mutex_;


    static std::vector<float> resample(const std::vector<float>& input, double inRate, double outRate) {
        if (input.empty()) return {};

        double ratio = inRate / outRate;
        size_t out_size = static_cast<size_t>(input.size() / ratio);
        std::vector<float> output(out_size);

        for (size_t i = 0; i < out_size; ++i) {
            double j = i * ratio;
            size_t idx0 = static_cast<size_t>(j);
            size_t idx1 = std::min(idx0 + 1, input.size() - 1);
            double frac = j - idx0;

            // Linear interpolation between two neighboring samples
            output[i] = static_cast<float>(input[idx0] * (1.0 - frac) + input[idx1] * frac);
        }

        return output;
    }

    static int StreamCallBack(const void* input, void*, unsigned long frameCount, const PaStreamCallbackTimeInfo* , PaStreamCallbackFlags, void* userData)
    {
        auto* self = static_cast<AudioCapture*>(userData);
        const auto* samples = static_cast<const float*>(input);
        if (!samples) return paContinue;

        std::vector<float> raw(samples, samples + frameCount);

        auto resampled = resample(
            raw,
            self->actual_SampleRate,   // 44100.0
            static_cast<double>(self->target_SampleRate)  // 16000.0
        );

        std::lock_guard<std::mutex> lock(self->buffer_mutex_);
        self->buffer_.insert(
            self->buffer_.end(),
            resampled.begin(),
            resampled.end()
        );

        while (static_cast<int>(self->buffer_.size())
            >= self->chunk_samples_) {

            std::vector<float> chunk(
                self->buffer_.begin(),
                self->buffer_.begin() + self->chunk_samples_
            );
            self->buffer_.erase(
                self->buffer_.begin(),
                self->buffer_.begin() + self->chunk_samples_
            );

            if (self->callback_) {
                self->callback_(std::move(chunk));
            }
        }

        return paContinue;
    }

    // Find the best input device 
    static PaDeviceIndex findBestInputDevice() {
        int n = Pa_GetDeviceCount();

        // Intel
        for (int i = 0; i < n; ++i) {
            const PaDeviceInfo* d = Pa_GetDeviceInfo(i);
            if (d->maxInputChannels < 1) continue;
            std::string name = d->name;
            if (name.find("Digital Microphone") != std::string::npos ||
                name.find("Smart Sound") != std::string::npos) {
                return i;
            }
        }

        // Realtek
        for (int i = 0; i < n; ++i) {
            const PaDeviceInfo* d = Pa_GetDeviceInfo(i);
            if (d->maxInputChannels < 1) continue;
            std::string name = d->name;
            if (name.find("Realtek") != std::string::npos) {
                return i;
            }
        }

        // System
        PaDeviceIndex def = Pa_GetDefaultInputDevice();
        if (def != paNoDevice) {
            return def;
        }

        throw std::runtime_error("No input audio device found");
    }

public:
    explicit AudioCapture(std::shared_ptr<const Config> config)
        : config_(std::move(config))
        , target_SampleRate(config_->SampleRate) // 16000
        , chunk_samples_(config_->SampleRate*
            config_->chunk_size / 1000) {

        PaError err = Pa_Initialize();
        if (err != paNoError) {
            throw std::runtime_error(
                std::string("PortAudio init failed: ") +
                Pa_GetErrorText(err)
            );
        }
    }

    ~AudioCapture() noexcept {
        stop();
        Pa_Terminate();
    }

    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;
    AudioCapture(AudioCapture&&) = delete;
    AudioCapture& operator=(AudioCapture&&) = delete;

    void start(AudioCallback callback) {
        callback_ = std::move(callback);

        PaDeviceIndex device = findBestInputDevice();
        const PaDeviceInfo* info = Pa_GetDeviceInfo(device);

        actual_SampleRate = info->defaultSampleRate;

        PaStreamParameters params{};
        params.device = device;
        params.channelCount = 1;
        params.sampleFormat = paFloat32;
        params.suggestedLatency = info->defaultLowInputLatency;
        params.hostApiSpecificStreamInfo = nullptr;

        PaError err = Pa_OpenStream(
            &stream_,
            &params,
            nullptr,
            actual_SampleRate,   // 44100.0
            512,
            paClipOff,
            &AudioCapture::StreamCallBack,
            this
        );

        if (err != paNoError) {
            throw std::runtime_error(
                std::string("Failed to open audio stream: ") +
                Pa_GetErrorText(err)
            );
        }

        err = Pa_StartStream(stream_);
        if (err != paNoError) {
            throw std::runtime_error(
                std::string("Failed to start stream: ") +
                Pa_GetErrorText(err)
            );
        }
    }

    void stop() noexcept {
        if (stream_) {
            Pa_StopStream(stream_);
            Pa_CloseStream(stream_);
            stream_ = nullptr;
        }
    }

    [[nodiscard]] bool isRecording() const noexcept {
        return stream_ != nullptr &&
            Pa_IsStreamActive(stream_) == 1;
    }
};