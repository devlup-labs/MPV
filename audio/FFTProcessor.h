#ifndef FFTPROCESSOR_H
#define FFTPROCESSOR_H

#include <vector>

using namespace std;

class FFTProcessor {
public:
    FFTProcessor(size_t bufferSize, int sampleRate = 44100);
    ~FFTProcessor();

    void computeFFT(const vector<float>& audioData);
    const vector<float>& getMagnitudes() const;

    float getBass() const { return bass; }
    float getMid() const { return mid; }
    float getTreble() const { return treble; }

    float getBassAtt() const { return bassAtt; }
    float getMidAtt() const { return midAtt; }
    float getTrebleAtt() const { return trebleAtt; }

private:
    size_t bufferSize;
    int sampleRate;
    vector<float> magnitudes;
    float* fftInput;
    float* fftOutput;
    void* fftPlan;  // Plan type depends on FFTW version

    // Raw band values
    float bass;
    float mid;
    float treble;

    // Attenuated/smoothed band values using EMA
    float bassAtt;
    float midAtt;
    float trebleAtt;

    // EMA smoothing factor (0.0 to 1.0)
    float smoothingFactor;

    void calculateBands();
};

#endif // FFTPROCESSOR_H
