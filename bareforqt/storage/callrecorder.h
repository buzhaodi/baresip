#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QSize>
#include <memory>

struct auframe;
struct VideoFrames;
struct SwrContext;

class CallRecorder : public QObject {
    Q_OBJECT
public:
    explicit CallRecorder(QObject *parent = nullptr);
    ~CallRecorder() override;

    QString start(quintptr video, quintptr audio, const QString &destination, bool separateChannels);
    void sample(const VideoFrames &frames);
    void stop();
    bool active() const { return audioStream != 0; }
    quintptr videoStream() const { return stream; }

    static void captureAudio(quintptr audio, bool outgoing, const struct auframe &frame);

signals:
    void finished(const QString &message, const QString &savedPath);

private:
    void complete(bool success, const QString &error);
    bool writeVideoFrames(qint64 target);
    bool encodeFrame(const VideoFrames &frames);

    QString destination;
    quintptr stream = 0, audioStream = 0;
    std::unique_ptr<QTemporaryDir> work;
    QElapsedTimer clock;
    struct AudioTrack {
        ~AudioTrack();
        QByteArray convert(const struct auframe &frame);
        QFile file;
        SwrContext *resampler = nullptr;
        unsigned sampleRate = 0;
        int peak = 0;
    };

    QFile videoFile;
    AudioTrack outgoingAudio, incomingAudio;
    QProcess encoder;
    QByteArray latestFrame;
    QSize videoSize;
    qint64 frameCount = 0, remoteKey = 0, localKey = 0;
    bool audioFailed = false, stereo = false, hasMedia = false;
};
