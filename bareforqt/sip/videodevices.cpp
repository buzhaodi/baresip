#include "videodevices.h"

#include <QDir>
#include <QFile>
#include <QObject>

extern "C" {
#include <re.h>
#include <baresip.h>
}

#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {
bool cameraAvailable(const QString &path)
{
#ifdef Q_OS_LINUX
    const int fd = open(QFile::encodeName(path).constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    v4l2_capability info{};
    const bool queried = ioctl(fd, VIDIOC_QUERYCAP, &info) == 0;
    close(fd);
    const auto capabilities = info.capabilities & V4L2_CAP_DEVICE_CAPS ? info.device_caps : info.capabilities;
    return queried && (capabilities & V4L2_CAP_VIDEO_CAPTURE) && (capabilities & V4L2_CAP_STREAMING);
#else
    Q_UNUSED(path)
    return false;
#endif
}
}

DeviceOptions linuxCameras()
{
    DeviceOptions devices;
    const QDir directory("/dev");
    for (const auto &name : directory.entryList({"video*"}, QDir::System | QDir::Files, QDir::Name)) {
        const auto path = directory.filePath(name);
        if (!cameraAvailable(path))
            continue;
        QFile description("/sys/class/video4linux/" + name + "/name");
        const auto camera = description.open(QIODevice::ReadOnly)
            ? QString::fromUtf8(description.readLine()).trimmed() : QString();
        devices.append({"v4l2," + path, camera.isEmpty() ? path : camera + " (" + path + ")"});
    }
    return devices;
}

VideoDevices configureVideoDevices()
{
    auto &config = conf_config()->video;
    const auto *sources = baresip_vidsrcl();
    const auto *codecs = baresip_vidcodecl();
    if (list_isempty(codecs))
        module_preload("vp8.so");
    if (list_isempty(codecs))
        return {false, QObject::tr("没有可用的视频编解码器。请在设置中启用 VP8 或其他视频编解码模块。")};

    if (!*config.src_mod) {
        const QDir devices("/dev");
        for (const auto &name : devices.entryList({"video*"}, QDir::System | QDir::Files, QDir::Name)) {
            const auto path = devices.filePath(name);
            if (!cameraAvailable(path))
                continue;
            if (!vidsrc_find(sources, "v4l2"))
                module_preload("v4l2.so");
            if (vidsrc_find(sources, "v4l2")) {
                str_ncpy(config.src_mod, "v4l2", sizeof(config.src_mod));
                str_ncpy(config.src_dev, QFile::encodeName(path).constData(), sizeof(config.src_dev));
            }
            break;
        }
    }

    if (*config.src_mod && !vidsrc_find(sources, config.src_mod)) {
        const QByteArray module = QByteArray(config.src_mod) + ".so";
        // Module names originate from video_source; paths belong in the device field.
        if (!module.contains('/') && !module.contains('\\'))
            module_preload(module.constData());
    }
    const bool sourceLoaded = *config.src_mod && vidsrc_find(sources, config.src_mod);
    const bool usable = sourceLoaded && (qstrcmp(config.src_mod, "v4l2") != 0 ||
                     cameraAvailable(QString::fromLocal8Bit(*config.src_dev ? config.src_dev : "/dev/video0")));
    if (!usable)
        return {false, QObject::tr("未找到可用的摄像头。仍可发起仅接收视频的通话。")};
    return {true, QObject::tr("视频源：%1").arg(QString::fromLocal8Bit(
                      *config.src_dev ? config.src_dev : config.src_mod))};
}
