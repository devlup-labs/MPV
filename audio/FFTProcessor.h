#ifndef FFTPROCESSOR_H
#define FFTPROCESSOR_H

#include <vector>

using namespace std;

struct FrequencyBands {
    float bass;
    float mid;
    float treble;
    float bassAtt;
    float midAtt;
    float trebleAtt;
};

class FFTProcessor {
public:
    FFTProcessor(size_t bufferSize, int sampleRate = 44100);
    ~FFTProcessor();

    void computeFFT(const vector<float>& audioData);
    const vector<float>& getMagnitudes() const;
    const FrequencyBands& getFrequencyBands() const;

private:
    static constexpr float EMA_ALPHA = 0.1f;

    size_t bufferSize;
    int sampleRate;
    vector<float> magnitudes;
    FrequencyBands bands;
    float* fftInput;
    float* fftOutput;
    void* fftPlan;  // Plan type depends on FFTW version

    void computeFrequencyBands();
    float averageMagnitudeForRange(float minFrequency, float maxFrequency) const;
    float smooth(float currentValue, float previousValue) const;
};

#endif // FFTPROCESSOR_H
