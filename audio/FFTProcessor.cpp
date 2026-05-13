#include "FFTProcessor.h"
#include <fftw3.h>
#include <cmath>
#include <iostream>

using namespace std;

FFTProcessor::FFTProcessor(size_t bufferSize, int sampleRate)
    : bufferSize(bufferSize), sampleRate(sampleRate), magnitudes(bufferSize / 2, 0.0f),
      bands{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f} {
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

    computeFrequencyBands();
}

const vector<float>& FFTProcessor::getMagnitudes() const {
    return magnitudes;
}

const FrequencyBands& FFTProcessor::getFrequencyBands() const {
    return bands;
}

void FFTProcessor::computeFrequencyBands() {
    const float bass = averageMagnitudeForRange(20.0f, 250.0f);
    const float mid = averageMagnitudeForRange(250.0f, 4000.0f);
    const float treble = averageMagnitudeForRange(4000.0f, sampleRate / 2.0f);

    bands.bass = bass;
    bands.mid = mid;
    bands.treble = treble;
    bands.bassAtt = smooth(bass, bands.bassAtt);
    bands.midAtt = smooth(mid, bands.midAtt);
    bands.trebleAtt = smooth(treble, bands.trebleAtt);
}

float FFTProcessor::averageMagnitudeForRange(float minFrequency, float maxFrequency) const {
    if (sampleRate <= 0 || bufferSize == 0 || magnitudes.empty()) {
        return 0.0f;
    }

    const float binWidth = static_cast<float>(sampleRate) / static_cast<float>(bufferSize);
    float total = 0.0f;
    size_t count = 0;

    for (size_t i = 0; i < magnitudes.size(); ++i) {
        const float frequency = static_cast<float>(i) * binWidth;
        if (frequency >= minFrequency && frequency < maxFrequency) {
            total += magnitudes[i];
            ++count;
        }
    }

    return count > 0 ? total / static_cast<float>(count) : 0.0f;
}

float FFTProcessor::smooth(float currentValue, float previousValue) const {
    return previousValue + EMA_ALPHA * (currentValue - previousValue);
}
