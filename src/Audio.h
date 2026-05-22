#ifndef AUDIO_H
#define AUDIO_H

#include <vector>
#include <string>
#include <mutex>
#include <condition_variable>
#include <portaudio.h>

using namespace std;

// Audio frequency band variables
struct AudioVariables {
    float bass;
    float mid;
    float treble;
    float bassAtt;   // Smoothed (EMA) bass
    float midAtt;    // Smoothed (EMA) mid
    float trebleAtt; // Smoothed (EMA) treble
};

class AudioProcessor {
public:
    AudioProcessor(size_t bufferSize);
    ~AudioProcessor();

    bool loadAudioFile(const string& fileName);

    vector<float> getFFTData();

    // Get extracted audio frequency band variables
    const AudioVariables& getAudioVariables() const;

    bool startProcessing();

    void cleanup();

private:
    size_t bufferSize;
    class AudioFileReader* audioReader;
    class FFTProcessor* fftProcessor;

    vector<float> sharedBuffer;
    mutex audioMutex;
    condition_variable bufferReady;
    bool isBufferReady;

    AudioVariables audioVars;
    float emaDecay;  // EMA smoothing factor

    void* stream;

    // Extract Bass/Mid/Treble from FFT magnitudes
    void extractBands(const vector<float>& magnitudes);

    static int audioCallback(const void* inputBuffer, void* outputBuffer, unsigned long framesPerBuffer,
                             const PaStreamCallbackTimeInfo* timeInfo, PaStreamCallbackFlags statusFlags, void* userData);
};


#endif 
