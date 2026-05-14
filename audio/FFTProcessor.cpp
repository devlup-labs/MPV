#include "FFTProcessor.h"
#include <fftw3.h>
#include <cmath>
#include <iostream>
#include <numeric>

using namespace std;

FFTProcessor::FFTProcessor(size_t bufferSize, int sampleRate)
    : bufferSize(bufferSize), sampleRate(sampleRate), magnitudes(bufferSize / 2, 0.0f),
      bass(0.0f), mid(0.0f), treble(0.0f),
      bassAtt(0.0f), midAtt(0.0f), trebleAtt(0.0f),
      smoothingFactor(0.2f) { // ProjectM style EMA smoothing factor
    // Allocate FFT input/output arrays
    fftInput = new float[bufferSize];
    fftOutput = new float[bufferSize];

    // Create FFTW plan
    fftPlan = fftwf_plan_r2r_1d(bufferSize, fftInput, fftOutput, FFTW_R2HC, FFTW_MEASURE);
    if (!fftPlan) {
        cerr << "Failed to create FFTW plan." << endl;
    }
}

FFTProcessor::~FFTProcessor() {
    // Destroy FFTW plan and free memory
    fftwf_destroy_plan(static_cast<fftwf_plan>(fftPlan));
    delete[] fftInput;
    delete[] fftOutput;
}

void FFTProcessor::computeFFT(const vector<float>& audioData) {
    if (audioData.size() < bufferSize) {
        cerr << "Audio data size is smaller than the buffer size." << endl;
        return;
    }

    // Copy audio data to fftInput
    for (size_t i = 0; i < bufferSize; ++i) {
        fftInput[i] = audioData[i];
    }

    // Execute FFT
    fftwf_execute(static_cast<fftwf_plan>(fftPlan));

    // Compute magnitudes from FFT output
    for (size_t i = 0; i < bufferSize / 2; ++i) {
        float real = fftOutput[i];
        float imag = (i == 0 || i == bufferSize / 2) ? 0 : fftOutput[bufferSize - i];
        magnitudes[i] = sqrt(real * real + imag * imag);
    }
    
    // Calculate bass, mid, treble and their attenuated versions
    calculateBands();
}

void FFTProcessor::calculateBands() {
    // ProjectM style frequency bands (approximate)
    // Bass: 20Hz - 250Hz
    // Mid: 250Hz - 2000Hz
    // Treble: 2000Hz - 20000Hz
    
    float hzPerBin = static_cast<float>(sampleRate) / bufferSize;
    
    size_t bassStartBin = max((size_t)1, static_cast<size_t>(20.0f / hzPerBin));
    size_t bassEndBin = min(bufferSize / 2, static_cast<size_t>(250.0f / hzPerBin));
    
    size_t midStartBin = bassEndBin;
    size_t midEndBin = min(bufferSize / 2, static_cast<size_t>(2000.0f / hzPerBin));
    
    size_t trebleStartBin = midEndBin;
    size_t trebleEndBin = min(bufferSize / 2, static_cast<size_t>(20000.0f / hzPerBin));

    auto calculateEnergy = [&](size_t start, size_t end) -> float {
        if (start >= end) return 0.0f;
        float energy = 0.0f;
        for (size_t i = start; i < end; ++i) {
            energy += magnitudes[i];
        }
        return energy / (end - start); // Average energy per bin in this band
    };

    // Calculate raw values
    bass = calculateEnergy(bassStartBin, bassEndBin);
    mid = calculateEnergy(midStartBin, midEndBin);
    treble = calculateEnergy(trebleStartBin, trebleEndBin);

    // Calculate smoothed/attenuated values using EMA (Exponential Moving Average)
    bassAtt = (bass * smoothingFactor) + (bassAtt * (1.0f - smoothingFactor));
    midAtt = (mid * smoothingFactor) + (midAtt * (1.0f - smoothingFactor));
    trebleAtt = (treble * smoothingFactor) + (trebleAtt * (1.0f - smoothingFactor));
}

const vector<float>& FFTProcessor::getMagnitudes() const {
    return magnitudes;
}
