#pragma once
// Lightweight PCM sonification engine for sorting visualization.
// Uses Qt6::Multimedia (QAudioSink) when SORTLAB_HAS_MULTIMEDIA is defined,
// and degrades safely to a silent stub otherwise or when no audio device exists.

#include <memory>

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QString>

#ifdef SORTLAB_HAS_MULTIMEDIA
class QAudioSink;
#endif

class AudioEngine : public QObject {
    Q_OBJECT

public:
    explicit AudioEngine(QObject* parent = nullptr);
    ~AudioEngine() override;

    // Compile-time support for Qt6::Multimedia.
    [[nodiscard]] static constexpr bool isCompiledWithMultimedia() noexcept {
#ifdef SORTLAB_HAS_MULTIMEDIA
        return true;
#else
        return false;
#endif
    }

    [[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
    void setEnabled(bool enabled);

    [[nodiscard]] double volume() const noexcept { return volume_; }
    void setVolume(double volume);

    // True when multimedia is compiled in and no permanent device error occurred.
    [[nodiscard]] bool isAvailable() const noexcept { return available_; }

    // Map an element value within [minValue, maxValue] to a tone (220..1200 Hz).
    // Throttled internally to avoid crackle/overload at high playback speeds.
    void playValue(int value, int minValue, int maxValue, bool isSwap = false);

    // Trigger a single soft PCM tone (fade-in/out envelope).
    void playTone(double frequencyHz, int durationMs = 46, bool isSwap = false);

    // Immediately silence any active voices (keeps device configuration intact).
    void silence();

    // Pure PCM pulse generator (16-bit signed mono) with smooth cosine fade-in/out.
    // Exposed for self-check verification even when muted.
    [[nodiscard]] static QByteArray synthesizePulsePcm(double frequencyHz, int sampleRate,
                                                       int durationMs, double amplitude = 0.65,
                                                       bool harmonic = false);

    [[nodiscard]] QString statusTooltip() const;

    static constexpr double kMinFreqHz = 220.0;
    static constexpr double kMaxFreqHz = 1200.0;
    static constexpr qint64 kThrottleMs = 30;

private:
#ifdef SORTLAB_HAS_MULTIMEDIA
    class ToneStreamDevice;
    bool ensureSinkStarted();
    void teardownSink();

    std::unique_ptr<QAudioSink> sink_;
    std::unique_ptr<ToneStreamDevice> stream_;
    int sampleRate_ = 44100;
#endif

    bool enabled_ = false;  // Muted by default so startup is silent.
    bool available_ = isCompiledWithMultimedia();
    double volume_ = 0.45;
    QElapsedTimer throttleClock_;
};
