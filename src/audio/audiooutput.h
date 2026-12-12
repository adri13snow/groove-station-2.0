#pragma once

#include <QObject>
#include <atomic>

#if defined(Q_OS_ANDROID)
struct AAudioStreamStruct;
typedef struct AAudioStreamStruct AAudioStream;
#else
class QAudioSink;
class QIODevice;
#endif

namespace mixxx {
class FxStation;
}

/// Plays what the FX Station makes (the Groove Station inside it, and the
/// effects over it) on the default output. Android: AAudio, in low latency
/// mode, with no library but the NDK. Elsewhere (to try the app on a
/// computer): QAudioSink.
class AudioOutput : public QObject {
    Q_OBJECT
  public:
    explicit AudioOutput(mixxx::FxStation* pStation, QObject* pParent = nullptr);
    ~AudioOutput() override;

    bool start();
    void stop();
    bool isRunning() const {
        return m_running;
    }
    int sampleRate() const {
        return m_sampleRate;
    }

    /// Fills interleaved stereo. Called by the audio thread (or, with
    /// QAudioSink, by its device).
    void render(float* pOut, int frames);

  private slots:
    void restart();

  private:
    mixxx::FxStation* const m_pStation;
    std::atomic<int> m_sampleRate;
    bool m_running;

#if defined(Q_OS_ANDROID)
    static void errorCallback(AAudioStream* pStream, void* pUser, int error);
    AAudioStream* m_pStream;
#else
    QAudioSink* m_pSink;
    QIODevice* m_pDevice;
#endif
};
