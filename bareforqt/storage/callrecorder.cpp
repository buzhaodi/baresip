#include "callrecorder.h"
#include "sip/videodisplay.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QPainter>
#include <QStandardPaths>
#include <QVector>
#include <QtEndian>
#include <algorithm>
#include <cmath>

extern "C" {
#include <re.h>
#include <rem.h>
#ifdef BAREFORQT_SWRESAMPLE
#include <libswresample/swresample.h>
#endif
}

namespace {
constexpr int samplesPerSecond = 48000;
constexpr int framesPerSecond = 30;
constexpr QSize maxVideoSize(1920, 1080);

QMutex captureMutex;
QHash<quintptr, CallRecorder *> audioRecorders;

void paintFrame(QPainter &painter, const QImage &image, const QRect &area)
{
    if (image.isNull())
        return;
    const auto size = image.size().scaled(area.size(), Qt::KeepAspectRatio);
    const QPoint origin(area.x() + (area.width() - size.width()) / 2,
                        area.y() + (area.height() - size.height()) / 2);
    painter.drawImage(QRect(origin, size), image);
}
}

CallRecorder::CallRecorder(QObject *parent) : QObject(parent)
{
    connect(&encoder, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false, tr("无法启动 FFmpeg。"));
    });
    connect(&encoder, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const bool ok = status == QProcess::NormalExit && code == 0;
        const auto error = QString::fromLocal8Bit(encoder.readAllStandardError()).trimmed();
        auto args = encoder.arguments();
        const auto h264 = args.indexOf("libx264");
        if (!ok && h264 >= 0 && error.contains("Unknown encoder")) {
            args.remove(h264, 5);
            args.insert(h264, "mpeg4");
            args.insert(h264 + 1, "-q:v");
            args.insert(h264 + 2, "2");
            encoder.start(encoder.program(), args);
            return;
        }
        complete(ok, error);
    });
}

CallRecorder::~CallRecorder()
{
    {
        QMutexLocker lock(&captureMutex);
        if (audioStream)
            audioRecorders.remove(audioStream);
    }
    if (encoder.state() != QProcess::NotRunning) {
        disconnect(&encoder, nullptr, this, nullptr);
        encoder.kill();
        encoder.waitForFinished();
        if (work)
            work->setAutoRemove(false);
    }
}

QString CallRecorder::start(quintptr video, quintptr audio, const QString &path, bool separateChannels)
{
    if (work || !audio)
        return tr("当前无法开始录制。");
    const auto ffmpeg = QStandardPaths::findExecutable("ffmpeg");
    if (ffmpeg.isEmpty())
        return tr("找不到 FFmpeg，无法保存通话录制。");
    if (QFileInfo::exists(path))
        return tr("目标文件已存在，请选择新的文件名。");
    auto directory = std::make_unique<QTemporaryDir>(
        QFileInfo(path).absoluteDir().filePath(".bareforqt-recording-XXXXXX"));
    if (!directory->isValid())
        return tr("无法在所选目录创建录制文件。");
    videoFile.setFileName(directory->filePath("video.mjpeg"));
    outgoingAudio.file.setFileName(directory->filePath("outgoing.pcm"));
    incomingAudio.file.setFileName(directory->filePath("incoming.pcm"));
    if ((video && !videoFile.open(QIODevice::WriteOnly)) || !outgoingAudio.file.open(QIODevice::WriteOnly)
        || !incomingAudio.file.open(QIODevice::WriteOnly)) {
        videoFile.close();
        outgoingAudio.file.close();
        incomingAudio.file.close();
        return tr("无法打开录制文件。");
    }
    stream = video;
    stereo = separateChannels;
    hasMedia = false;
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
        audioRecorders.insert(audioStream, this);
    }
    return {};
}

CallRecorder::AudioTrack::~AudioTrack()
{
#ifdef BAREFORQT_SWRESAMPLE
    swr_free(&resampler);
#endif
}

QByteArray CallRecorder::AudioTrack::convert(const struct auframe &frame)
{
    const qsizetype sourceFrames = frame.sampc / frame.ch;
    if (!sourceFrames)
        return {};
    QVector<float> mono(sourceFrames);
    for (qsizetype index = 0; index < sourceFrames; ++index) {
        float sum = 0;
        for (unsigned channel = 0; channel < frame.ch; ++channel) {
            const auto offset = index * frame.ch + channel;
            const auto value = frame.fmt == AUFMT_FLOAT
                ? static_cast<const float *>(frame.sampv)[offset]
                : qFromLittleEndian<qint16>(static_cast<const uchar *>(frame.sampv) + offset * 2) / 32768.f;
            sum += std::isfinite(value) ? value : 0.f;
        }
        mono[index] = sum / frame.ch;
    }

#ifdef BAREFORQT_SWRESAMPLE
    if (sampleRate != frame.srate) {
        swr_free(&resampler);
        sampleRate = frame.srate;
        if (sampleRate != samplesPerSecond) {
#if LIBAVUTIL_VERSION_MAJOR >= 57
            AVChannelLayout layout = AV_CHANNEL_LAYOUT_MONO;
            swr_alloc_set_opts2(&resampler, &layout, AV_SAMPLE_FMT_FLT, samplesPerSecond,
                                &layout, AV_SAMPLE_FMT_FLT, sampleRate, 0, nullptr);
#else
            resampler = swr_alloc_set_opts(nullptr, AV_CH_LAYOUT_MONO, AV_SAMPLE_FMT_FLT, samplesPerSecond,
                                          AV_CH_LAYOUT_MONO, AV_SAMPLE_FMT_FLT, sampleRate, 0, nullptr);
#endif
            if (resampler && swr_init(resampler) < 0)
                swr_free(&resampler);
        }
    }
    if (resampler) {
        const int capacity = swr_get_out_samples(resampler, sourceFrames);
        if (capacity <= 0)
            return {};
        QVector<float> output(capacity);
        const auto *source = reinterpret_cast<const uint8_t *>(mono.constData());
        auto *destination = reinterpret_cast<uint8_t *>(output.data());
        const int count = swr_convert(resampler, &destination, capacity, &source, sourceFrames);
        if (count <= 0)
            return {};
        output.resize(count);
        mono.swap(output);
    } else
#endif
    if (frame.srate != samplesPerSecond) {
        QVector<float> output(sourceFrames * samplesPerSecond / frame.srate);
        for (qsizetype i = 0; i < output.size(); ++i) {
            const qint64 position = i * static_cast<qint64>(frame.srate);
            const auto index = position / samplesPerSecond;
            const float weight = (position % samplesPerSecond) / static_cast<float>(samplesPerSecond);
            output[i] = mono[index] * (1 - weight) + mono[qMin(index + 1, sourceFrames - 1)] * weight;
        }
        mono.swap(output);
    }

    QByteArray pcm(mono.size() * 2, Qt::Uninitialized);
    for (qsizetype index = 0; index < mono.size(); ++index) {
        const auto value = static_cast<qint16>(std::clamp(mono[index], -1.f, 32767.f / 32768) * 32768);
        peak = qMax(peak, std::abs(static_cast<int>(value)));
        qToLittleEndian(value, pcm.data() + index * 2);
    }
    return pcm;
}

void CallRecorder::captureAudio(quintptr audio, bool outgoing, const struct auframe &frame)
{
    QMutexLocker lock(&captureMutex);
    auto *recorder = audioRecorders.value(audio);
    if (!recorder || recorder->audioFailed
        || !frame.sampv || !frame.srate || !frame.ch
        || (frame.fmt != AUFMT_S16LE && frame.fmt != AUFMT_FLOAT))
        return;
    auto &track = outgoing ? recorder->outgoingAudio : recorder->incomingAudio;
    const auto pcm = track.convert(frame);
    if (pcm.isEmpty())
        return;
    const qint64 end = recorder->clock.elapsed() * samplesPerSecond / 1000;
    const qint64 current = track.file.pos() / 2;
    const qint64 target = qMax<qint64>(0, end - static_cast<qint64>(frame.sampc / frame.ch) *
                                          samplesPerSecond / frame.srate);
    if ((current == 0 || target > current + samplesPerSecond / 5) && !track.file.seek(target * 2)) {
        recorder->audioFailed = true;
        return;
    }
    recorder->audioFailed = track.file.write(pcm) != pcm.size();
}

bool CallRecorder::encodeFrame(const VideoFrames &frames)
{
    QImage canvas(videoSize, QImage::Format_RGB32);
    canvas.fill(Qt::black);
    {
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const int panelWidth = videoSize.width() / 2;
        const QRect remoteArea(0, 0, panelWidth, videoSize.height());
        const QRect localArea(panelWidth, 0, panelWidth, videoSize.height());
        QFont labelFont = painter.font();
        labelFont.setPixelSize(qBound(12, panelWidth / 24, 32));
        painter.setFont(labelFont);
        const int margin = qMax(4, panelWidth / 48);
        const auto drawPanel = [&](const QRect &area, const QImage &image,
                                   const QString &label, const QString &emptyText) {
            if (image.isNull()) {
                painter.fillRect(area, QColor("#171d27"));
                painter.setPen(Qt::white);
                painter.drawText(area, Qt::AlignCenter, emptyText);
            } else {
                paintFrame(painter, image, area);
            }
            const auto metrics = painter.fontMetrics();
            const QRect badge(area.topLeft() + QPoint(margin, margin),
                              QSize(metrics.horizontalAdvance(label) + margin * 2,
                                    metrics.height() + margin));
            painter.fillRect(badge, QColor(0, 0, 0, 180));
            painter.setPen(Qt::white);
            painter.drawText(badge, Qt::AlignCenter, label);
        };
        drawPanel(remoteArea, frames.remote, tr("对端"), tr("暂无对端画面"));
        drawPanel(localArea, frames.local, tr("本地"), tr("暂无本地摄像头画面"));
    }
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    if (!canvas.save(&buffer, "JPEG", 95))
        return false;
    latestFrame = std::move(jpeg);
    return true;
}

void CallRecorder::sample(const VideoFrames &frames)
{
    const qint64 target = clock.elapsed() * framesPerSecond / 1000;
    if (!stream || (frameCount && target < frameCount))
        return;
    const auto &main = frames.remote.isNull() ? frames.local : frames.remote;
    if (videoSize.isEmpty()) {
        if (main.isNull() || (frames.remote.isNull() && target < framesPerSecond / 2))
            return;
        auto panel = main.size();
        const QSize maxPanel(maxVideoSize.width() / 2, maxVideoSize.height());
        if (panel.width() > maxPanel.width() || panel.height() > maxPanel.height())
            panel.scale(maxPanel, Qt::KeepAspectRatio);
        videoSize = QSize(qMax(2, panel.width()) * 2, qMax(2, panel.height() & ~1));
    }
    if (!latestFrame.isEmpty() && !writeVideoFrames(target)) {
        stop();
        return;
    }
    if (latestFrame.isEmpty() || frames.remote.cacheKey() != remoteKey || frames.local.cacheKey() != localKey) {
        if (!encodeFrame(frames)) {
            stop();
            return;
        }
        remoteKey = frames.remote.cacheKey();
        localKey = frames.local.cacheKey();
    }
    if (!writeVideoFrames(target + 1))
        stop();
}

bool CallRecorder::writeVideoFrames(qint64 target)
{
    while (frameCount < target) {
        if (videoFile.write(latestFrame) != latestFrame.size())
            return false;
        ++frameCount;
    }
    return true;
}

void CallRecorder::stop()
{
    if (!active())
        return;
    bool audioOk;
    {
        QMutexLocker lock(&captureMutex);
        audioRecorders.remove(audioStream);
        audioStream = 0;
        audioOk = !audioFailed;
    }
    const bool video = stream != 0;
    stream = 0;
    if (video && latestFrame.isEmpty()) {
        videoSize = QSize(1280, 360);
        encodeFrame({});
    }
    const bool videoOk = !video || (!latestFrame.isEmpty() &&
        writeVideoFrames(1 + clock.elapsed() * framesPerSecond / 1000) && videoFile.flush());
    const auto audioTime = video ? frameCount * 1000 / framesPerSecond : qMax<qint64>(1, clock.elapsed());
    const qint64 audioSize = audioTime * samplesPerSecond / 1000 * 2;
    hasMedia = frameCount > 0 || outgoingAudio.file.pos() > 0 || incomingAudio.file.pos() > 0;
    for (auto *file : {&outgoingAudio.file, &incomingAudio.file}) {
        const bool written = file->flush() && file->resize(audioSize);
        audioOk = audioOk && written;
        file->close();
    }
    videoFile.close();
    latestFrame.clear();
    if (!videoOk || !audioOk || !hasMedia) {
        complete(false, hasMedia ? tr("录制文件写入失败。") : tr("本次录制没有采集到媒体。"));
        return;
    }
    const auto rate = QString::number(samplesPerSecond);
    QStringList args = {"-nostdin", "-v", "error", "-y",
        "-f", "s16le", "-ar", rate, "-ac", "1", "-i", "outgoing.pcm",
        "-f", "s16le", "-ar", rate, "-ac", "1", "-i", "incoming.pcm"};
    if (video)
        args << "-framerate" << QString::number(framesPerSecond) << "-f" << "mjpeg" << "-i" << "video.mjpeg";
    const auto gain = [](int peak) {
        // Apply one gain per direction so pauses do not cause level pumping.
        return QString::number(peak >= 100 ? std::clamp(20000.0 / peak, 1.0, 10.0) : 1.0);
    };
    const QString volume = QString("[0:a]volume=%1[local];[1:a]volume=%2[remote];")
                               .arg(gain(outgoingAudio.peak), gain(incomingAudio.peak));
    args << "-filter_complex" << (volume + (stereo
        ? "[local][remote]join=inputs=2:channel_layout=stereo:map=0.0-FL|1.0-FR[a]"
        : "[local][remote]amix=inputs=2:duration=longest:dropout_transition=0[a]"));
    if (video)
        args << "-map" << "2:v";
    args << "-map" << "[a]";
    if (video)
        args << "-c:v" << "libx264" << "-preset" << "veryfast" << "-crf" << "18"
             << "-pix_fmt" << "yuv420p" << "-c:a" << "aac" << "-b:a"
             << (stereo ? "192k" : "128k") << "-shortest"
             << "-movflags" << "+faststart" << "recording.mp4";
    else
        args << "-c:a" << "pcm_s16le" << "recording.wav";
    encoder.setWorkingDirectory(work->path());
    encoder.setArguments(args);
    encoder.start();
}

void CallRecorder::complete(bool success, const QString &error)
{
    if (!work)
        return;
    const bool saved = success && QFile::rename(work->filePath("recording." + QFileInfo(destination).suffix().toLower()), destination);
    if (!saved && hasMedia)
        work->setAutoRemove(false);
    const auto message = saved ? tr("录制已保存到 %1").arg(QDir::toNativeSeparators(destination))
        : hasMedia ? tr("保存录制失败。%1 临时文件在 %2").arg(error, work->path())
                         : error;
    work.reset();
    emit finished(message, saved ? destination : QString());
}
