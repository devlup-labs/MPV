#include "FFTProcessor.h"
#include <fftw3.h>
#include <cmath>
#include <iostream>

using namespace std;

FFTProcessor::FFTProcessor(size_t bufferSize, int sampleRate)
    : bufferSize(bufferSize), sampleRate(sampleRate), magnitudes(bufferSize / 2, 0.0f),
      bass(0.0f), mid(0.0f), treble(0.0f), bassAtt(0.0f), midAtt(0.0f), trebleAtt(0.0f) {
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

    // Compute Audio Variables (Bass, Mid, Treble)
    float newBass = 0.0f;
    float newMid = 0.0f;
    float newTreble = 0.0f;
    
    int bassCount = 0;
    int midCount = 0;
    int trebleCount = 0;

    for (size_t i = 1; i < bufferSize / 2; ++i) {
        float freq = static_cast<float>(i * sampleRate) / bufferSize;
        float mag = magnitudes[i];

        if (freq >= 20.0f && freq < 250.0f) {
            newBass += mag;
            bassCount++;
        } else if (freq >= 250.0f && freq < 2000.0f) {
            newMid += mag;
            midCount++;
        } else if (freq >= 2000.0f && freq < 20000.0f) {
            newTreble += mag;
            trebleCount++;
        }
    }

    if (bassCount > 0) newBass /= bassCount;
    if (midCount > 0) newMid /= midCount;
    if (trebleCount > 0) newTreble /= trebleCount;

    bass = newBass;
    mid = newMid;
    treble = newTreble;

    // EMA for attenuated values (alpha = 0.2)
    float alpha = 0.2f;
    if (bassAtt == 0.0f && midAtt == 0.0f && trebleAtt == 0.0f) {
        bassAtt = bass;
        midAtt = mid;
        trebleAtt = treble;
    } else {
        bassAtt = alpha * bass + (1.0f - alpha) * bassAtt;
        midAtt = alpha * mid + (1.0f - alpha) * midAtt;
        trebleAtt = alpha * treble + (1.0f - alpha) * trebleAtt;
    }
}

const vector<float>& FFTProcessor::getMagnitudes() const {
    return magnitudes;
}

float FFTProcessor::getBass() const { return bass; }
float FFTProcessor::getMid() const { return mid; }
float FFTProcessor::getTreble() const { return treble; }
float FFTProcessor::getBassAtt() const { return bassAtt; }
float FFTProcessor::getMidAtt() const { return midAtt; }
float FFTProcessor::getTrebleAtt() const { return trebleAtt; }
