#include "audio/audiooutput.h"

#include <QMetaObject>
#include <algorithm>
#include <cmath>

#include "engine/fxstation/fxstation.h"
#include "moc_audiooutput.cpp"

namespace {
// The engine is given at most this many frames at a time
constexpr int kMaxChunkFrames = 512;
constexpr int kFallbackSampleRate = 48000;
} // namespace

void AudioOutput::render(float* pOut, int frames) {
    const float sampleRate = static_cast<float>(m_sampleRate.load(std::memory_order_relaxed));
    int done = 0;
    while (done < frames) {
        const int chunk = std::min(kMaxChunkFrames, frames - done);
        float* pChunk = pOut + 2 * done;
        // The FX Station processes the mix in place: there is no input, so
        // it starts silent and the Groove Station adds its sounds to it
        std::fill(pChunk, pChunk + 2 * chunk, 0.f);
        m_pStation->process(pChunk, chunk, sampleRate);
        for (int i = 0; i < 2 * chunk; ++i) {
            if (!std::isfinite(pChunk[i])) {
                pChunk[i] = 0.f;
            }
        }
        done += chunk;
    }
}

#if defined(Q_OS_ANDROID)
// ---------------------------------------------------------------- Android
#include <aaudio/AAudio.h>

AudioOutput::AudioOutput(mixxx::FxStation* pStation, QObject* pParent)
        : QObject(pParent),
          m_pStation(pStation),
          m_sampleRate(kFallbackSampleRate),
          m_running(false),
          m_pStream(nullptr) {
}

AudioOutput::~AudioOutput() {
    stop();
}

namespace {
// Underruns seen so far on the open stream: each new one makes the buffer
// one burst longer (up to its capacity), so a slow phone settles by itself
std::atomic<int32_t> s_lastXRuns{0};

aaudio_data_callback_result_t dataCallback(
        AAudioStream* pStream, void* pUser, void* pAudioData, int32_t frames) {
    static_cast<AudioOutput*>(pUser)->render(static_cast<float*>(pAudioData), frames);
    const int32_t xruns = AAudioStream_getXRunCount(pStream);
    if (xruns > s_lastXRuns.load(std::memory_order_relaxed)) {
        s_lastXRuns.store(xruns, std::memory_order_relaxed);
        const int32_t burst = AAudioStream_getFramesPerBurst(pStream);
        const int32_t grown = AAudioStream_getBufferSizeInFrames(pStream) + burst;
        AAudioStream_setBufferSizeInFrames(
                pStream, std::min(grown, AAudioStream_getBufferCapacityInFrames(pStream)));
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
} // namespace

void AudioOutput::errorCallback(AAudioStream*, void* pUser, int error) {
    // The output went away (headphones, a USB card): open it again, from the
    // main thread, since a stream can't be closed from its own callback
    if (error == AAUDIO_ERROR_DISCONNECTED) {
        auto* pSelf = static_cast<AudioOutput*>(pUser);
        QMetaObject::invokeMethod(pSelf, "restart", Qt::QueuedConnection);
    }
}

bool AudioOutput::start() {
    if (m_running) {
        return true;
    }
    AAudioStreamBuilder* pBuilder = nullptr;
    if (AAudio_createStreamBuilder(&pBuilder) != AAUDIO_OK) {
        return false;
    }
    AAudioStreamBuilder_setDirection(pBuilder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setPerformanceMode(pBuilder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(pBuilder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setFormat(pBuilder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(pBuilder, 2);
    // The sample rate is left to the device, which is the one with no
    // resampling; the engine follows it
    AAudioStreamBuilder_setDataCallback(pBuilder, dataCallback, this);
    AAudioStreamBuilder_setErrorCallback(pBuilder,
            reinterpret_cast<AAudioStream_errorCallback>(&AudioOutput::errorCallback),
            this);

    const aaudio_result_t opened = AAudioStreamBuilder_openStream(pBuilder, &m_pStream);
    AAudioStreamBuilder_delete(pBuilder);
    if (opened != AAUDIO_OK || !m_pStream) {
        m_pStream = nullptr;
        return false;
    }
    m_sampleRate.store(AAudioStream_getSampleRate(m_pStream));
    // Four bursts and at least 256 frames (two bursts underran: that is the
    // crackle); it grows by itself if the device still underruns
    s_lastXRuns.store(0);
    AAudioStream_setBufferSizeInFrames(m_pStream,
            std::min(std::max(4 * AAudioStream_getFramesPerBurst(m_pStream), 256),
                    AAudioStream_getBufferCapacityInFrames(m_pStream)));
    if (AAudioStream_requestStart(m_pStream) != AAUDIO_OK) {
        AAudioStream_close(m_pStream);
        m_pStream = nullptr;
        return false;
    }
    m_running = true;
    return true;
}

void AudioOutput::stop() {
    if (m_pStream) {
        AAudioStream_requestStop(m_pStream);
        AAudioStream_close(m_pStream);
        m_pStream = nullptr;
    }
    m_running = false;
}

#else
// ---------------------------------------------------------------- Desktop
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>

namespace {
/// The device that QAudioSink reads from: it asks the engine for each block
class RenderDevice : public QIODevice {
  public:
    explicit RenderDevice(AudioOutput* pOutput, QObject* pParent)
            : QIODevice(pParent),
              m_pOutput(pOutput) {
        open(QIODevice::ReadOnly);
    }
    bool isSequential() const override {
        return true;
    }

  protected:
    qint64 readData(char* pData, qint64 maxSize) override {
        const int frames = static_cast<int>(maxSize / (2 * sizeof(float)));
        m_pOutput->render(reinterpret_cast<float*>(pData), frames);
        return static_cast<qint64>(frames) * 2 * sizeof(float);
    }
    qint64 writeData(const char*, qint64) override {
        return -1;
    }

  private:
    AudioOutput* const m_pOutput;
};
} // namespace

AudioOutput::AudioOutput(mixxx::FxStation* pStation, QObject* pParent)
        : QObject(pParent),
          m_pStation(pStation),
          m_sampleRate(kFallbackSampleRate),
          m_running(false),
          m_pSink(nullptr),
          m_pDevice(nullptr) {
}

AudioOutput::~AudioOutput() {
    stop();
}

bool AudioOutput::start() {
    if (m_running) {
        return true;
    }
    QAudioFormat format;
    format.setSampleRate(kFallbackSampleRate);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Float);
    m_sampleRate.store(kFallbackSampleRate);
    m_pSink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format, this);
    m_pSink->setBufferSize(kFallbackSampleRate / 20 * 2 * static_cast<int>(sizeof(float)));
    m_pDevice = new RenderDevice(this, this);
    m_pSink->start(m_pDevice);
    m_running = true;
    return true;
}

void AudioOutput::stop() {
    if (m_pSink) {
        m_pSink->stop();
        delete m_pSink;
        m_pSink = nullptr;
    }
    delete m_pDevice;
    m_pDevice = nullptr;
    m_running = false;
}
#endif

void AudioOutput::restart() {
    stop();
    start();
}
