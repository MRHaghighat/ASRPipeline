#pragma once

#include <string>

struct Config {
    int SampleRate = 16000; //Whisper paper
    int Channels = 1; //mono

    std::string Language = "auto";
    std::string Path = "C:\\Users\\haghi\\source\\repos\\ASR_Pipeline\\model\\whisper.cpp\\models\\ggml-small.bin";
	int Threads = 4; // 0 for auto-detect
    bool Translate = false;

    float speech_threshold = 0.0001f; //ebergy for speech
    int chunk_size = 1100; //milisecond

};
