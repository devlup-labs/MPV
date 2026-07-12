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

    float getBass() const;
    float getMid() const;
    float getTreble() const;
    float getBassAtt() const;
    float getMidAtt() const;
    float getTrebleAtt() const;

private:
    size_t bufferSize;
    int sampleRate;
    vector<float> magnitudes;
    float* fftInput;
    float* fftOutput;
    void* fftPlan;  // Plan type depends on FFTW version

    float bass, mid, treble;
    float bassAtt, midAtt, trebleAtt;
};

#endif // FFTPROCESSOR_H
