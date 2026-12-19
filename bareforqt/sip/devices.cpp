#include "devices.h"
#include "videodevices.h"

#include <QFile>
#include <QDir>
#include <QObject>
#include <QRegularExpression>

extern "C" {
#include <re.h>
#include <baresip.h>
#ifdef BAREFORQT_FFMPEG
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/hwcontext.h>
#endif
}

namespace {
QString text(const char *name)
{
    return QString::fromUtf8(name ? name : "");
}

DeviceOptions alsaHardware(bool recording)
{
    DeviceOptions result;
    QFile file("/proc/asound/pcm");
    if (!file.open(QIODevice::ReadOnly))
        return result;
    const QRegularExpression fields(R"(^(\d+)-(\d+):\s*([^:]+):)");
    const QString capability = recording ? QStringLiteral("capture") : QStringLiteral("playback");
    for (const auto &line : file.readAll().split('\n')) {
        const auto row = QString::fromUtf8(line);
        const auto match = fields.match(row);
        if (!match.hasMatch() || !row.contains(capability))
            continue;
        const auto device = QStringLiteral("plughw:%1,%2").arg(match.captured(1).toInt()).arg(match.captured(2).toInt());
        result.append({"alsa," + device, match.captured(3).trimmed() + " (" + device + ")"});
    }
    return result;
}

void appendDevices(DeviceOptions &options, const QString &module, const struct list *devices,
                   bool audio, bool recording)
{
    if (audio) {
        QString name = module + ",default";
        if (module == "aubridge" || module == "ausine")
            name = module + "," + (module == "ausine" ? "440" : "default");
        options.append({name, QObject::tr("%1 · 默认设备").arg(module)});
    }
    for (auto *entry = list_head(devices); entry; entry = entry->next) {
        const auto name = text(static_cast<const struct mediadev *>(entry->data)->name);
        if (name.isEmpty() || (name == "default" && audio))
            continue;
        options.append({module + "," + name, name + " (" + module + ")"});
    }
    if (module == "alsa")
        options.append(alsaHardware(recording));
}

DeviceOptions videoInputs()
{
    auto list = linuxCameras();
    for (auto *item = list_head(baresip_vidsrcl()); item; item = item->next) {
        const auto *source = static_cast<const struct vidsrc *>(item->data);
        const auto name = text(source->name);
        if (name == "v4l2")
            continue;
#ifdef Q_OS_WIN
        if (name == "dshow" && !list_isempty(&source->dev_list))
            list.append({"dshow,nil", QObject::tr("默认摄像头 (dshow)")});
#endif
        if (name == "fakevideo")
            list.append({"fakevideo,nil", QObject::tr("测试画面 (fakevideo)")});
        else
            appendDevices(list, name, &source->dev_list, false, false);
    }
    return list;
}

#ifdef BAREFORQT_FFMPEG
void collectFfmpegOptions(DeviceCatalog &catalog)
{
    void *state = nullptr;
    while (const auto *codec = av_codec_iterate(&state)) {
        if (codec->type != AVMEDIA_TYPE_VIDEO)
            continue;
        const QString name = text(codec->name);
        const QString description = text(codec->long_name);
        const DeviceOption entry{name, description.isEmpty() ? name : name + " · " + description};
        if (av_codec_is_decoder(codec)) {
            catalog.videoDecoders.append(entry);
            if (codec->id == AV_CODEC_ID_H264)
                catalog.h264Decoders.append(entry);
            if (codec->id == AV_CODEC_ID_HEVC)
                catalog.h265Decoders.append(entry);
        }
        if (av_codec_is_encoder(codec)) {
            if (codec->id == AV_CODEC_ID_H264)
                catalog.h264Encoders.append(entry);
            if (codec->id == AV_CODEC_ID_HEVC)
                catalog.h265Encoders.append(entry);
        }
    }

    state = nullptr;
    while (const auto *format = av_demuxer_iterate(&state)) {
        const auto name = text(format->name).section(u',', 0, 0);
        catalog.inputFormats.append({name, name + " · " + text(format->long_name)});
    }
    auto type = AV_HWDEVICE_TYPE_NONE;
    while ((type = av_hwdevice_iterate_types(type)) != AV_HWDEVICE_TYPE_NONE)
        catalog.videoAccelerators.append(text(av_hwdevice_get_type_name(type)));
}
#endif
}

DeviceCatalog collectDevices()
{
    DeviceCatalog catalog;
    for (auto *item = list_head(baresip_ausrcl()); item; item = item->next) {
        const auto *source = static_cast<const struct ausrc *>(item->data);
        appendDevices(catalog.microphones, text(source->name), &source->dev_list, true, true);
    }
    for (auto *item = list_head(baresip_auplayl()); item; item = item->next) {
        const auto *output = static_cast<const struct auplay *>(item->data);
        appendDevices(catalog.speakers, text(output->name), &output->dev_list, true, false);
    }
    catalog.cameras = videoInputs();
    for (auto *item = list_head(baresip_vidispl()); item; item = item->next) {
        const auto *display = static_cast<const struct vidisp *>(item->data);
        const auto name = text(display->name);
        if (!name.isEmpty() && name != "bareforqt")
            catalog.displays.append({name + ",nil", name});
    }
    for (auto *item = list_head(baresip_aucodecl()); item; item = item->next) {
        const auto *codec = static_cast<const struct aucodec *>(item->data);
        catalog.audioCodecs.append(QStringLiteral("%1/%2/%3").arg(text(codec->name)).arg(codec->srate).arg(codec->ch));
    }
    for (auto *item = list_head(baresip_vidcodecl()); item; item = item->next) {
        const auto *codec = static_cast<const struct vidcodec *>(item->data);
        catalog.videoCodecs.append(text(codec->name));
    }
    catalog.audioCodecs.removeDuplicates();
    catalog.videoCodecs.removeDuplicates();
    catalog.interfaces = QDir("/sys/class/net").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
#ifdef BAREFORQT_FFMPEG
    collectFfmpegOptions(catalog);
#endif
    return catalog;
}
