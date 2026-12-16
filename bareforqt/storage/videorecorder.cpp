#include "videorecorder.h"
#include "sip/videodisplay.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QPainter>
#include <QStandardPaths>
#include <QtEndian>
#include <algorithm>
#include <cmath>

extern "C" {
#include <re.h>
#include <rem.h>
}

namespace {
constexpr int samplesPerSecond = 16000;
constexpr int framesPerSecond = 10;
constexpr QSize outputSize(640, 360);

QMutex captureMutex;
VideoRecorder *audioRecorder = nullptr;

void paintFrame(QPainter &painter, const QImage &image, const QRect &area)
{
    if (image.isNull())
        return;
    const auto size = image.size().scaled(area.size(), Qt::KeepAspectRatio);
    painter.drawImage(QRect(area.center() - QPoint(size.width() / 2, size.height() / 2), size), image);
}
}

VideoRecorder::VideoRecorder(QObject *parent) : QObject(parent)
{
    connect(&encoder, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false, tr("无法启动 FFmpeg。"));
    });
    connect(&encoder, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const bool ok = status == QProcess::NormalExit && code == 0;
        complete(ok, ok ? QString() : QString::fromLocal8Bit(encoder.readAllStandardError()).trimmed());
    });
}

VideoRecorder::~VideoRecorder()
{
    {
        QMutexLocker lock(&captureMutex);
        if (audioRecorder == this)
            audioRecorder = nullptr;
    }
    if (encoder.state() != QProcess::NotRunning) {
        disconnect(&encoder, nullptr, this, nullptr);
        encoder.kill();
        encoder.waitForFinished();
        if (work)
            work->setAutoRemove(false);
    }
}

QString VideoRecorder::start(const QString &call, quintptr video, quintptr audio, const QString &path)
{
    if (busy() || !video || !audio)
        return tr("当前无法开始录像。");
    const auto ffmpeg = QStandardPaths::findExecutable("ffmpeg");
    if (ffmpeg.isEmpty())
        return tr("找不到 FFmpeg，无法录制 MP4。");
    if (QFileInfo::exists(path))
        return tr("目标文件已存在，请选择新的文件名。");
    auto directory = std::make_unique<QTemporaryDir>(
        QFileInfo(path).absoluteDir().filePath(".bareforqt-recording-XXXXXX"));
    if (!directory->isValid())
        return tr("无法在所选目录创建录制文件。");
    videoFile.setFileName(directory->filePath("video.mjpeg"));
    outgoingAudio.setFileName(directory->filePath("outgoing.pcm"));
    incomingAudio.setFileName(directory->filePath("incoming.pcm"));
    if (!videoFile.open(QIODevice::WriteOnly) || !outgoingAudio.open(QIODevice::WriteOnly)
        || !incomingAudio.open(QIODevice::WriteOnly)) {
        videoFile.close();
        outgoingAudio.close();
        incomingAudio.close();
        return tr("无法打开录制文件。");
    }
    id = call;
    stream = video;
    destination = path;
    encoder.setProgram(ffmpeg);
    work = std::move(directory);
    frameCount = 0;
    latestFrame.clear();
    {
        QMutexLocker lock(&captureMutex);
        audioStream = audio;
        audioFailed = false;
        clock.start();
        audioRecorder = this;
    }
    return {};
}

void VideoRecorder::captureAudio(quintptr audio, bool outgoing, const struct auframe &frame)
{
    QMutexLocker lock(&captureMutex);
    auto *recorder = audioRecorder;
    if (!recorder || recorder->audioStream != audio || recorder->audioFailed
        || !frame.sampv || !frame.srate || !frame.ch
        || (frame.fmt != AUFMT_S16LE && frame.fmt != AUFMT_FLOAT))
        return;
    const qint64 sourceFrames = frame.sampc / frame.ch;
    const qint64 count = sourceFrames * samplesPerSecond / frame.srate;
    if (count <= 0)
        return;
    auto &file = outgoing ? recorder->outgoingAudio : recorder->incomingAudio;
    const qint64 end = recorder->clock.elapsed() * samplesPerSecond / 1000;
    const qint64 current = file.pos() / 2;
    const qint64 target = qMax<qint64>(0, end - count);
    if (target > current + samplesPerSecond / 10 && !file.seek(target * 2)) {
        recorder->audioFailed = true;
        return;
    }
    QByteArray pcm(count * 2, Qt::Uninitialized);
    for (qint64 index = 0; index < count; ++index) {
        const auto offset = index * frame.srate / samplesPerSecond * frame.ch;
        double sum = 0;
        for (unsigned channel = 0; channel < frame.ch; ++channel) {
            if (frame.fmt == AUFMT_FLOAT)
                sum += static_cast<const float *>(frame.sampv)[offset + channel] * 32767;
            else
                sum += qFromLittleEndian<qint16>(static_cast<const uchar *>(frame.sampv)
                                                 + (offset + channel) * 2);
        }
        const double sample = sum / frame.ch;
        qToLittleEndian<qint16>(std::isfinite(sample) ? std::clamp(sample, -32768.0, 32767.0) : 0,
                                pcm.data() + index * 2);
    }
    recorder->audioFailed = file.write(pcm) != pcm.size();
}

void VideoRecorder::sample(const VideoFrames &frames)
{
    if (!stream || (frameCount > 0 && clock.elapsed() * framesPerSecond / 1000 < frameCount))
        return;
    if (!frames.remote.isNull() || !frames.local.isNull()) {
        QImage canvas(outputSize, QImage::Format_RGB32);
        canvas.fill(Qt::black);
        {
            QPainter painter(&canvas);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            paintFrame(painter, frames.remote.isNull() ? frames.local : frames.remote, canvas.rect());
            if (!frames.remote.isNull() && !frames.local.isNull()) {
                const QRect inset(470, 228, 160, 122);
                painter.fillRect(inset, Qt::black);
                paintFrame(painter, frames.local, inset);
            }
        }
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        if (!canvas.save(&buffer, "JPEG", 85)) {
            stop();
            return;
        }
        latestFrame = std::move(jpeg);
    }
    if (!latestFrame.isEmpty() && !writeVideoFrames())
        stop();
}

bool VideoRecorder::writeVideoFrames()
{
    const qint64 target = 1 + clock.elapsed() * framesPerSecond / 1000;
    while (frameCount < target) {
        if (videoFile.write(latestFrame) != latestFrame.size())
            return false;
        ++frameCount;
    }
    return true;
}

void VideoRecorder::stop()
{
    if (!stream)
        return;
    bool audioOk;
    {
        QMutexLocker lock(&captureMutex);
        audioRecorder = nullptr;
        audioOk = !audioFailed;
    }
    stream = 0;
    id.clear();
    const bool videoOk = !latestFrame.isEmpty() && writeVideoFrames() && videoFile.flush();
    const qint64 audioSize = frameCount * samplesPerSecond / framesPerSecond * 2;
    for (auto *file : {&outgoingAudio, &incomingAudio}) {
        const bool padded = file->size() >= audioSize || file->resize(audioSize);
        audioOk = audioOk && padded && file->flush();
        file->close();
    }
    videoFile.close();
    latestFrame.clear();
    if (!videoOk || !audioOk) {
        complete(false, frameCount ? tr("录制文件写入失败。") : tr("本次录制没有收到视频画面。"));
        return;
    }
    const auto rate = QString::number(samplesPerSecond);
    encoder.setWorkingDirectory(work->path());
    encoder.setArguments({"-nostdin", "-v", "error", "-framerate", QString::number(framesPerSecond),
                          "-f", "mjpeg", "-i", "video.mjpeg",
                          "-f", "s16le", "-ar", rate, "-ac", "1", "-i", "outgoing.pcm",
                          "-f", "s16le", "-ar", rate, "-ac", "1", "-i", "incoming.pcm",
                          "-filter_complex", "[1:a][2:a]amix=inputs=2:duration=longest:dropout_transition=0[a]",
                          "-map", "0:v", "-map", "[a]", "-c:v", "mpeg4", "-q:v", "4",
                          "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest",
                          "-movflags", "+faststart", "recording.mp4"});
    encoder.start();
}

void VideoRecorder::complete(bool success, const QString &error)
{
    if (!work)
        return;
    const bool saved = success && QFile::rename(work->filePath("recording.mp4"), destination);
    if (!saved && frameCount > 0)
        work->setAutoRemove(false);
    const auto message = saved ? tr("录像已保存到 %1").arg(QDir::toNativeSeparators(destination))
        : frameCount > 0 ? tr("保存录像失败。%1 临时文件在 %2").arg(error, work->path())
                         : error;
    work.reset();
    emit finished(message);
}
