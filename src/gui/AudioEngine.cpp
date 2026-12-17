#include "AudioEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>

#ifdef SORTLAB_HAS_MULTIMEDIA
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>
#include <QMutex>
#include <QMutexLocker>
#endif

namespace {

constexpr double kTwoPi = 2.0 * std::numbers::pi_v<double>;

double smoothEnvelope(int pos, int total, int fadeIn, int fadeOut) noexcept {
    if (total <= 0 || pos < 0 || pos >= total) return 0.0;
    double env = 1.0;
    if (fadeIn > 0 && pos < fadeIn) {
        const double u = static_cast<double>(pos) / static_cast<double>(fadeIn);
        env *= 0.5 * (1.0 - std::cos(std::numbers::pi_v<double> * u));
    }
    const int rem = total - 1 - pos;
    if (fadeOut > 0 && rem < fadeOut) {
        const double u = static_cast<double>(rem) / static_cast<double>(fadeOut);
        env *= 0.5 * (1.0 - std::cos(std::numbers::pi_v<double> * u));
    }
    return env;
}

}  // namespace

#ifdef SORTLAB_HAS_MULTIMEDIA

class AudioEngine::ToneStreamDevice final : public QIODevice {
public:
    ToneStreamDevice(const QAudioFormat& format, QObject* parent = nullptr)
        : QIODevice(parent), format_(format) {
        open(QIODevice::ReadOnly);
    }

    void trigger(double frequencyHz, int durationMs, double gain, bool harmonic) {
        const int sr = std::max(8000, format_.sampleRate());
        const int total = std::max(16, (sr * std::clamp(durationMs, 15, 250)) / 1000);
        const int fadeIn = std::min(total / 4, std::max(8, (sr * 5) / 1000));
        const int fadeOut = std::min(total / 2, std::max(16, (sr * 14) / 1000));

        QMutexLocker lock(&mutex_);
        Voice* target = nullptr;
        int oldestPos = -1;
        for (Voice& v : voices_) {
            if (!v.active) {
                target = &v;
                break;
            }
            if (v.samplePos > oldestPos) {
                oldestPos = v.samplePos;
                target = &v;
            }
        }
        if (target == nullptr) return;

        target->active = true;
        target->phase = 0.0;
        target->phaseInc = kTwoPi * frequencyHz / static_cast<double>(sr);
        target->samplePos = 0;
        target->totalSamples = total;
        target->fadeInSamples = fadeIn;
        target->fadeOutSamples = fadeOut;
        target->gain = std::clamp(gain, 0.0, 1.0);
        target->harmonic = harmonic;
    }

    void clear() {
        QMutexLocker lock(&mutex_);
        for (Voice& v : voices_) v.active = false;
    }

    [[nodiscard]] bool isSequential() const override { return true; }

    [[nodiscard]] qint64 bytesAvailable() const override {
        return std::max<qint64>(4096, QIODevice::bytesAvailable());
    }

protected:
    qint64 readData(char* data, qint64 maxlen) override {
        const int channels = std::max(1, format_.channelCount());
        const int bytesPerSample = format_.bytesPerSample();
        const int bytesPerFrame = channels * bytesPerSample;
        if (bytesPerFrame <= 0 || maxlen < bytesPerFrame) return 0;

        const qint64 frames = maxlen / bytesPerFrame;
        const auto sampleFmt = format_.sampleFormat();

        QMutexLocker lock(&mutex_);
        for (qint64 f = 0; f < frames; ++f) {
            double mixed = 0.0;
            for (Voice& v : voices_) {
                if (!v.active) continue;
                const double env =
                    smoothEnvelope(v.samplePos, v.totalSamples, v.fadeInSamples, v.fadeOutSamples);
                double wave = std::sin(v.phase);
                if (v.harmonic) {
                    // Subtle warm triangle/2nd-harmonic tint for swap/write events.
                    wave = 0.78 * wave + 0.22 * std::sin(2.0 * v.phase);
                }
                mixed += wave * env * v.gain;

                v.phase += v.phaseInc;
                if (v.phase >= kTwoPi) v.phase -= kTwoPi;
                ++v.samplePos;
                if (v.samplePos >= v.totalSamples) {
                    v.active = false;
                }
            }

            // Soft limiter prevents clipping / digital crackle when voices overlap.
            const double sample = std::tanh(mixed * 0.9);
            char* framePtr = data + f * bytesPerFrame;

            if (sampleFmt == QAudioFormat::Float) {
                const auto val = static_cast<float>(sample);
                for (int c = 0; c < channels; ++c) {
                    std::memcpy(framePtr + c * bytesPerSample, &val, sizeof(float));
                }
            } else if (sampleFmt == QAudioFormat::Int32) {
                const auto val = static_cast<std::int32_t>(std::clamp(sample, -1.0, 1.0) * 2147483000.0);
                for (int c = 0; c < channels; ++c) {
                    std::memcpy(framePtr + c * bytesPerSample, &val, sizeof(std::int32_t));
                }
            } else if (sampleFmt == QAudioFormat::UInt8) {
                const auto val = static_cast<std::uint8_t>(
                    std::clamp((sample + 1.0) * 127.5, 0.0, 255.0));
                for (int c = 0; c < channels; ++c) {
                    std::memcpy(framePtr + c * bytesPerSample, &val, sizeof(std::uint8_t));
                }
            } else {
                const auto val = static_cast<std::int16_t>(std::clamp(sample, -1.0, 1.0) * 32000.0);
                for (int c = 0; c < channels; ++c) {
                    std::memcpy(framePtr + c * bytesPerSample, &val, sizeof(std::int16_t));
                }
            }
        }
        return frames * bytesPerFrame;
    }

    qint64 writeData(const char*, qint64) override { return 0; }

private:
    struct Voice {
        bool active = false;
        double phase = 0.0;
        double phaseInc = 0.0;
        int samplePos = 0;
        int totalSamples = 0;
        int fadeInSamples = 0;
        int fadeOutSamples = 0;
        double gain = 0.0;
        bool harmonic = false;
    };

    QAudioFormat format_;
    QMutex mutex_;
    std::array<Voice, 4> voices_{};
};

#endif  // SORTLAB_HAS_MULTIMEDIA

AudioEngine::AudioEngine(QObject* parent) : QObject(parent) {}

AudioEngine::~AudioEngine() {
#ifdef SORTLAB_HAS_MULTIMEDIA
    teardownSink();
#endif
}

void AudioEngine::setEnabled(bool enabled) {
    if (!isCompiledWithMultimedia()) {
        enabled_ = false;
        available_ = false;
        return;
    }
    if (enabled_ == enabled) return;
    enabled_ = enabled;

#ifdef SORTLAB_HAS_MULTIMEDIA
    if (enabled_) {
        if (!ensureSinkStarted()) {
            enabled_ = false;
        }
    } else {
        teardownSink();
    }
#endif
}

void AudioEngine::setVolume(double volume) {
    volume_ = std::clamp(volume, 0.0, 1.0);
#ifdef SORTLAB_HAS_MULTIMEDIA
    if (sink_) {
        sink_->setVolume(static_cast<qreal>(volume_));
    }
#endif
}

void AudioEngine::playValue(int value, int minValue, int maxValue, bool isSwap) {
    if (!enabled_ || !available_) return;
    const double span = static_cast<double>(maxValue) - static_cast<double>(minValue);
    const double norm = (span > 0.0)
                            ? std::clamp((static_cast<double>(value) - minValue) / span, 0.0, 1.0)
                            : 0.5;
    const double freq = kMinFreqHz + norm * (kMaxFreqHz - kMinFreqHz);
    playTone(freq, isSwap ? 52 : 40, isSwap);
}

void AudioEngine::playTone(double frequencyHz, int durationMs, bool isSwap) {
    if (!enabled_ || !available_) return;
    if (throttleClock_.isValid() && throttleClock_.elapsed() < kThrottleMs) {
        return;
    }
    throttleClock_.restart();

#ifdef SORTLAB_HAS_MULTIMEDIA
    if (!ensureSinkStarted() || !stream_) return;
    const double freq = std::clamp(frequencyHz, 80.0, 4000.0);
    const double gain = isSwap ? 0.55 : 0.42;
    stream_->trigger(freq, durationMs, gain, isSwap);
#else
    (void)frequencyHz;
    (void)durationMs;
    (void)isSwap;
#endif
}

void AudioEngine::silence() {
#ifdef SORTLAB_HAS_MULTIMEDIA
    if (stream_) stream_->clear();
#endif
}

QByteArray AudioEngine::synthesizePulsePcm(double frequencyHz, int sampleRate, int durationMs,
                                           double amplitude, bool harmonic) {
    const int sr = std::max(8000, sampleRate);
    const int total = std::max(16, (sr * std::clamp(durationMs, 10, 500)) / 1000);
    const int fadeIn = std::min(total / 4, std::max(8, (sr * 5) / 1000));
    const int fadeOut = std::min(total / 2, std::max(16, (sr * 14) / 1000));
    const double freq = std::clamp(frequencyHz, 80.0, 4000.0);
    const double amp = std::clamp(amplitude, 0.0, 1.0);

    QByteArray pcm;
    pcm.resize(static_cast<qsizetype>(total) * static_cast<qsizetype>(sizeof(std::int16_t)));
    auto* out = reinterpret_cast<std::int16_t*>(pcm.data());
    const double phaseInc = kTwoPi * freq / static_cast<double>(sr);
    double phase = 0.0;
    for (int i = 0; i < total; ++i) {
        const double env = smoothEnvelope(i, total, fadeIn, fadeOut);
        double wave = std::sin(phase);
        if (harmonic) {
            wave = 0.78 * wave + 0.22 * std::sin(2.0 * phase);
        }
        const double sample = std::clamp(wave * env * amp, -1.0, 1.0);
        out[i] = static_cast<std::int16_t>(sample * 32000.0);
        phase += phaseInc;
        if (phase >= kTwoPi) phase -= kTwoPi;
    }
    return pcm;
}

QString AudioEngine::statusTooltip() const {
    if (!isCompiledWithMultimedia()) {
        return QStringLiteral("Звук недоступен: проект собран без Qt6::Multimedia");
    }
    if (!available_) {
        return QStringLiteral("Звук недоступен: не найдено аудиоустройство вывода");
    }
    return enabled_ ? QStringLiteral("Выключить озвучивание операций (Mute)")
                    : QStringLiteral("Включить озвучивание операций (220–1200 Гц)");
}

#ifdef SORTLAB_HAS_MULTIMEDIA

bool AudioEngine::ensureSinkStarted() {
    if (sink_ && stream_) {
        if (sink_->state() == QtAudio::StoppedState || sink_->state() == QtAudio::SuspendedState) {
            sink_->start(stream_.get());
        }
        return sink_->error() == QtAudio::NoError;
    }

    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull()) {
        available_ = false;
        return false;
    }

    QAudioFormat fmt;
    fmt.setSampleRate(44100);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!device.isFormatSupported(fmt)) {
        fmt = device.preferredFormat();
        if (!fmt.isValid()) {
            available_ = false;
            return false;
        }
    }

    sampleRate_ = fmt.sampleRate();
    stream_ = std::make_unique<ToneStreamDevice>(fmt);
    sink_ = std::make_unique<QAudioSink>(device, fmt);
    if (sink_->isNull()) {
        teardownSink();
        available_ = false;
        return false;
    }

    // Compact low-latency buffer (~45 ms) prevents lag while avoiding underruns.
    const qsizetype targetBytes =
        static_cast<qsizetype>(std::max(1024, (sampleRate_ * 45) / 1000)) * fmt.bytesPerFrame();
    sink_->setBufferSize(targetBytes);
    sink_->setVolume(static_cast<qreal>(volume_));
    sink_->start(stream_.get());

    if (sink_->error() != QtAudio::NoError) {
        teardownSink();
        available_ = false;
        return false;
    }

    available_ = true;
    return true;
}

void AudioEngine::teardownSink() {
    if (sink_) {
        sink_->stop();
        sink_.reset();
    }
    if (stream_) {
        stream_->clear();
        stream_->close();
        stream_.reset();
    }
}

#endif  // SORTLAB_HAS_MULTIMEDIA
