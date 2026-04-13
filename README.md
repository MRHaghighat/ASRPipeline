# ASR Pipeline
# A Real-Time Speech Recognition in Modern C++20

An Automatic Speech Recognition pipeline built from scratch in C++20, wrapping [Whisper.cpp](https://github.com/ggerganov/whisper.cpp). Supports real-time microphone input transcription on Windows.

---

## What This Is

This project started as a learning exercise and turned into something genuinely useful. The goal was to build a real ASR pipeline using modern C++ idioms throughout.

The pipeline takes audio (from a microphone), runs it through Voice Activity Detection to filter out silence, extracts features, and feeds the result into Whisper for transcription. Every component is connected through shared ownership, proper lifetime management, and thread-safe interfaces.

```
Microphone / WAV file
        |
  AudioCapture                — PortAudio RAII wrapper, handles resampling
        |
  VADProcessor                — filters silence, only passes real speech
        |
  FeatureExtractor            — prepares audio for the model
        |
     Decoder                  — coordinates VAD check + Whisper inference
        |
  Model                 — RAII over Whisper.cpp C API
        |
  std::optional<std::string>  — transcribed text or nothing
```

---

## Features

- Real-time microphone transcription with automatic device selection
- Automatic sample rate detection and resampling (handles 44100 Hz → 16000 Hz)
- Voice Activity Detection
- Thread-safe pipeline, multiple threads can call `process()` concurrently
- Multilingual, pass any Whisper-supported language code or use `auto` detection
- Cross-platform — same codebase runs on Linux (tested on WSL/Ubuntu) and Windows (tested on Windows 11 with VS2026)

---

## C++ Concepts Demonstrated

This project was built specifically to showcase modern C++ in a realistic domain:

- **RAII** : `Model` wraps `whisper_context*` with a custom `unique_ptr` deleter. The model loads in the constructor and frees itself on destruction. No manual cleanup anywhere.
- **Rule of Zero** : most components own only RAII members, so the compiler generates correct copy/move/destruction automatically
- **Rule of Five** : applied only where raw resources are managed (move-only `Model`)
- **shared_ptr / weak_ptr** : `Config` is shared across all components. `Decoder` holds a `weak_ptr` to `VAD` — it observes without owning
- **std::optional** : `Process()` returns `optional<string>`. No sentinel values, no output parameters, no exceptions for "no speech detected"
- **Move semantics** : audio chunks moved through the pipeline, no unnecessary copies
- **std::mutex + lock_guard** : `ASRPipeline::Process()` is fully thread-safe

---

## Building

### Prerequisites

- C++20 compiler (GCC 11+, Clang 13+, or MSVC in VS2022/2026)
- CMake (bundled with Visual Studio on Windows, or `apt install cmake` on Linux)
- [whisper.cpp](https://github.com/ggerganov/whisper.cpp) built from source
- [PortAudio](http://www.portaudio.com/) for microphone support
- A Whisper model file (`ggml-small.bin` recommended to start)

### Linux

```bash
# Install PortAudio
sudo apt install libportaudio2 libportaudio-dev portaudio19-dev

# Build whisper.cpp
cd model/whisper.cpp
cmake -B build && cmake --build build --config Release -j$(nproc)

# Download model
bash models/download-ggml-model.sh small

# Build the pipeline
mkdir build && cd build
cmake .. && cmake --build . -j$(nproc)
```

### Windows (Visual Studio 2022/2026)

```powershell
# Install vcpkg and PortAudio
cd C:\
git clone https://github.com/microsoft/vcpkg.git
cd C:\vcpkg
.\bootstrap-vcpkg.bat
.\vcpkg integrate install
.\vcpkg install portaudio:x64-windows

# Build whisper.cpp (from Developer PowerShell)
cd model\whisper.cpp
cmake -B build -A x64
cmake --build build --config Release -j4

# Download model manually from:
# https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.bin
# Place in: models\ggml-small.bin

# Build from Developer PowerShell for VS
mkdir cmake-build-release && cd cmake-build-release
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build . --config Release -j4
```

---

## Running

```bash
# Transcribe the bundled JFK test sample
./asr_pipeline

# Real-time microphone (English)
./asr_pipeline mic

# Real-time microphone (German)
./asr_pipeline mic de

# Auto-detect language
./asr_pipeline mic auto
```

---

## Configuration

Everything lives in `Config`:

```cpp
Config{
    .sample_rate   = 16000,    // Hz — Whisper requires 16kHz
    .language      = "auto",   // or "en", "de", "fr", etc.
    .model_path    = "...",    // absolute path to ggml-*.bin
    .n_threads     = 4,        // CPU threads for inference
    .vad_threshold = 0.02f,    // RMS energy threshold — raise to filter more noise
    .chunk_size_ms = 1500      // milliseconds per processing chunk
}
```

---

## Challenges We Ran Into

Honestly, this project had more rough edges than expected. Here's what actually happened.

### The WSL Audio Problem

We started developing on WSL (Windows Subsystem for Linux) running inside CLion on Windows. Everything compiled and ran, but there was no microphone. WSL doesn't have access to Windows audio hardware — it sees nothing. ALSA reports no cards, PortAudio finds no devices, and that's that.

The fix was to build natively on Windows. This sounds simple but meant setting up the entire toolchain from scratch: Visual Studio 2026, a standalone vcpkg instance (VS has its own bundled vcpkg but it only works in manifest mode — it rejects the classic `vcpkg install` command), and rebuilding whisper.cpp with MSVC.

### The Sample Rate Mess

Windows audio devices almost universally run at 44100 Hz or 48000 Hz. Whisper requires 16000 Hz. PortAudio throws `Invalid sample rate` if you ask for 16000 Hz on a device that doesn't support it natively.

The first attempt was integer decimation — divide by 3 for 48000→16000. That's a clean ratio and works well. But our device was actually running at 44100 Hz, giving a ratio of 2.75625 — not an integer. Integer decimation at that ratio produces the wrong output rate and Whisper gets audio that sounds vaguely right but is actually running at 22050 Hz instead of 16000 Hz. The model gets confused and returns nothing.

The fix was proper sinc interpolation resampling that handles arbitrary non-integer ratios. After that, transcription worked.

### Whisper Returning Empty Strings

This one took a while. Whisper was receiving audio, `whisper_full()` returned 0 (success), but `whisper_full_n_segments()` returned 0 too. Adding debug prints to print `min/max/RMS` of the audio before inference revealed the problem — the first few chunks had very low RMS values (noise floor) and the language was set to German while we were speaking English. Whisper with a forced language and no matching speech just produces nothing rather than guessing.

Switching to `language = "auto"` and raising the VAD threshold to filter out near-silence chunks fixed it immediately.

### The Application Control Policy

Visual Studio 2026 on a managed Windows machine refused to launch the compiled executable — "An Application Control policy has blocked this file." This is a Windows security feature that blocks unsigned executables from untrusted build paths.

Running from Developer PowerShell directly, or copying the binary to a trusted location (Desktop), bypassed it.

---

## Model Options

| Model | Size | Speed | Quality |
|-------|------|-------|---------|
| tiny | 39 MB | Very fast | Basic |
| base | 74 MB | Fast | Decent |
| small | 244 MB | Good | Good |
| medium | 769 MB | Slower | Better |
| large | 1.5 GB | Slow | Best |

For real-time use on CPU, `small` is a reasonable default. `medium` gives noticeably better accuracy especially for German. Download from [Hugging Face](https://huggingface.co/ggerganov/whisper.cpp).

---

## What's Next

- Replace the simple sinc resampler with libsamplerate for better audio quality
- Add a ring buffer between capture and processing to reduce latency
- Integrate Silero VAD (neural VAD) instead of simple energy thresholding
- Add ITN (Inverse Text Normalization) for numbers and dates — relevant for the German NLP use case this was originally designed for
- GPU inference via CUDA (whisper.cpp supports it, just needs the right build flags)

---

## Acknowledgements

[whisper.cpp](https://github.com/ggerganov/whisper.cpp) by Georgi Gerganov — without this, none of it runs.
[PortAudio](http://www.portaudio.com/) for making cross-platform audio actually manageable.
