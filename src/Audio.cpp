#include "Audio.h"
#include "../audio/AudioReader.h"
#include "../audio/FFTProcessor.h"
#include <portaudio.h>
#include <iostream>
#include <algorithm>

using namespace std;

AudioProcessor::AudioProcessor(size_t bufferSize) 
    : bufferSize(bufferSize), audioReader(nullptr), fftProcessor(nullptr), stream(nullptr), isBufferReady(false), emaDecay(0.1f) {
    sharedBuffer.resize(bufferSize);
    audioVars = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
}

AudioProcessor::~AudioProcessor() {
    cleanup();
}

bool AudioProcessor::loadAudioFile(const string& fileName) {
    audioReader = new AudioFileReader();
    if (!audioReader->loadFile(fileName)) {
        cerr << "Failed to load audio file: " << fileName << endl;
        return false;
    }
    fftProcessor = new FFTProcessor(bufferSize);
    return true;
}

bool AudioProcessor::startProcessing() {
    if (!audioReader || !fftProcessor) {
        cerr << "AudioProcessor not initialized properly." << endl;
        return false;
    }

    Pa_Initialize();
    Pa_OpenDefaultStream(&stream, 0, 1, paFloat32, audioReader->getSampleRate(), bufferSize, audioCallback, this);
    Pa_StartStream(static_cast<PaStream*>(stream));
    return true;
}

void AudioProcessor::cleanup() {
    if (stream) {
        Pa_StopStream(static_cast<PaStream*>(stream));
        Pa_CloseStream(static_cast<PaStream*>(stream));
        stream = nullptr;
    }
    Pa_Terminate();

    delete fftProcessor;
    fftProcessor = nullptr;

    delete audioReader;
    audioReader = nullptr;
}

vector<float> AudioProcessor::getFFTData() {
    unique_lock<mutex> lock(audioMutex);
    bufferReady.wait(lock, [this] { return isBufferReady; });

    fftProcessor->computeFFT(sharedBuffer);
    auto magnitudes = fftProcessor->getMagnitudes();

    // Extract frequency band variables
    extractBands(magnitudes);

    isBufferReady = false;
    return magnitudes;
}

const AudioVariables& AudioProcessor::getAudioVariables() const {
    return audioVars;
}

void AudioProcessor::extractBands(const vector<float>& magnitudes) {
    /*
     * Extract Bass, Mid, and Treble loudness from FFT magnitudes.
     * Frequency band ranges (approximate, based on typical audio):
     *   Bass:   20 Hz - 250 Hz  → bins 0 to ~sampleRate*250/(bufferSize)
     *   Mid:    250 Hz - 4000 Hz
     *   Treble: 4000 Hz - 20000 Hz
     *
     * For a typical 44100 Hz sample rate with 1024 buffer:
     *   bin resolution = 44100 / 1024 ≈ 43 Hz per bin
     *   Bass: bins 0-5
     *   Mid:  bins 6-93
     *   Treble: bins 94-465
     */
    if (magnitudes.empty()) return;

    size_t n = magnitudes.size(); // bufferSize / 2
    float sampleRate = audioReader ? audioReader->getSampleRate() : 44100.0f;
    float binResolution = sampleRate / (float)(bufferSize);

    // Define band boundaries in bins
    size_t bassEnd = min((size_t)(250.0f / binResolution), n);
    size_t midEnd = min((size_t)(4000.0f / binResolution), n);

    // Compute average energy for each band
    float bassEnergy = 0.0f;
    for (size_t i = 0; i < bassEnd; ++i) {
        bassEnergy += magnitudes[i];
    }
    bassEnergy = (bassEnd > 0) ? bassEnergy / (float)bassEnd : 0.0f;

    float midEnergy = 0.0f;
    for (size_t i = bassEnd; i < midEnd; ++i) {
        midEnergy += magnitudes[i];
    }
    midEnergy = (midEnd > bassEnd) ? midEnergy / (float)(midEnd - bassEnd) : 0.0f;

    float trebleEnergy = 0.0f;
    for (size_t i = midEnd; i < n; ++i) {
        trebleEnergy += magnitudes[i];
    }
    trebleEnergy = (n > midEnd) ? trebleEnergy / (float)(n - midEnd) : 0.0f;

    // Normalize to 0-1 range (soft clamp)
    audioVars.bass = min(bassEnergy / 50.0f, 1.0f);
    audioVars.mid = min(midEnergy / 30.0f, 1.0f);
    audioVars.treble = min(trebleEnergy / 15.0f, 1.0f);

    // Apply EMA smoothing for attenuated versions
    audioVars.bassAtt = audioVars.bassAtt * (1.0f - emaDecay) + audioVars.bass * emaDecay;
    audioVars.midAtt = audioVars.midAtt * (1.0f - emaDecay) + audioVars.mid * emaDecay;
    audioVars.trebleAtt = audioVars.trebleAtt * (1.0f - emaDecay) + audioVars.treble * emaDecay;
}

int AudioProcessor::audioCallback(const void* inputBuffer, void* outputBuffer, unsigned long framesPerBuffer,
                                   const PaStreamCallbackTimeInfo* timeInfo, PaStreamCallbackFlags statusFlags, void* userData) {
    AudioProcessor* processor = static_cast<AudioProcessor*>(userData);
    float* out = static_cast<float*>(outputBuffer);
    auto& leftChannel = processor->audioReader->getLeftChannel();

    static size_t currentOffset = 0;
    if (currentOffset + framesPerBuffer <= leftChannel.size()) {
        copy(leftChannel.begin() + currentOffset, leftChannel.begin() + currentOffset + framesPerBuffer, out);

        {
            lock_guard<mutex> lock(processor->audioMutex);
            copy(leftChannel.begin() + currentOffset, leftChannel.begin() + currentOffset + framesPerBuffer, processor->sharedBuffer.begin());
            processor->isBufferReady = true;
        }
        processor->bufferReady.notify_one();
        currentOffset += framesPerBuffer;
    } else {
        return paComplete;
    }

    return paContinue;
}
