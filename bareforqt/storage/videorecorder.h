#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <memory>

struct auframe;
struct VideoFrames;

class VideoRecorder : public QObject {
    Q_OBJECT
public:
    explicit VideoRecorder(QObject *parent = nullptr);
    ~VideoRecorder() override;

    QString start(const QString &id, quintptr video, quintptr audio, const QString &destination);
    void sample(const VideoFrames &frames);
    void stop();
    bool busy() const { return work != nullptr; }
    QString callId() const { return id; }
    quintptr videoStream() const { return stream; }

    static void captureAudio(quintptr audio, bool outgoing, const struct auframe &frame);

signals:
    void finished(const QString &message);

private:
    void complete(bool success, const QString &error);
    bool writeVideoFrames();

    QString id, destination;
    quintptr stream = 0, audioStream = 0;
    std::unique_ptr<QTemporaryDir> work;
    QElapsedTimer clock;
    QFile videoFile, outgoingAudio, incomingAudio;
    QProcess encoder;
    QByteArray latestFrame;
    qint64 frameCount = 0;
    bool audioFailed = false;
};
