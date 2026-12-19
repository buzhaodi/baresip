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
void preloadVideoModule(const QByteArray &name)
{
#ifdef Q_OS_WIN
    module_preload((name + ".dll").constData());
#else
    module_preload((name + ".so").constData());
#endif
}

#ifdef Q_OS_LINUX
bool cameraAvailable(const QString &path)
{
    const int fd = open(QFile::encodeName(path).constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    v4l2_capability info{};
    const bool queried = ioctl(fd, VIDIOC_QUERYCAP, &info) == 0;
    close(fd);
    const auto capabilities = info.capabilities & V4L2_CAP_DEVICE_CAPS ? info.device_caps : info.capabilities;
    return queried && (capabilities & V4L2_CAP_VIDEO_CAPTURE) && (capabilities & V4L2_CAP_STREAMING);
}
#endif
}

DeviceOptions linuxCameras()
{
    DeviceOptions devices;
#ifdef Q_OS_LINUX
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
#endif
    return devices;
}

VideoDevices configureVideoDevices()
{
    auto &config = conf_config()->video;
    const auto *sources = baresip_vidsrcl();
    const auto *codecs = baresip_vidcodecl();
    if (list_isempty(codecs)) {
#ifdef Q_OS_WIN
        preloadVideoModule("avcodec");
#else
        preloadVideoModule("vp8");
#endif
    }
#ifdef Q_OS_WIN
    if (!*config.src_mod) {
        if (!vidsrc_find(sources, "dshow"))
            preloadVideoModule("dshow");
        if (vidsrc_find(sources, "dshow")) {
            str_ncpy(config.src_mod, "dshow", sizeof(config.src_mod));
            config.src_dev[0] = '\0';
        }
    }
#endif
    if (list_isempty(codecs))
#ifdef Q_OS_WIN
        return {false, QObject::tr("没有可用的视频编解码器。请在设置中启用视频编解码模块。")};
#else
        return {false, QObject::tr("没有可用的视频编解码器。请在设置中启用 VP8 或其他视频编解码模块。")};
#endif

#ifdef Q_OS_LINUX
    if (!*config.src_mod) {
        const QDir devices("/dev");
        for (const auto &name : devices.entryList({"video*"}, QDir::System | QDir::Files, QDir::Name)) {
            const auto path = devices.filePath(name);
            if (!cameraAvailable(path))
                continue;
            if (!vidsrc_find(sources, "v4l2"))
                preloadVideoModule("v4l2");
            if (vidsrc_find(sources, "v4l2")) {
                str_ncpy(config.src_mod, "v4l2", sizeof(config.src_mod));
                str_ncpy(config.src_dev, QFile::encodeName(path).constData(), sizeof(config.src_dev));
            }
            break;
        }
    }
#endif
    if (*config.src_mod && !vidsrc_find(sources, config.src_mod)) {
        const QByteArray module(config.src_mod);
        if (!module.contains('/') && !module.contains('\\'))
            preloadVideoModule(module);
    }
    const auto *source = *config.src_mod ? vidsrc_find(sources, config.src_mod) : nullptr;
    bool usable = source != nullptr;
#ifdef Q_OS_WIN
    if (source && qstrcmp(config.src_mod, "dshow") == 0) {
        const bool useDefault = !*config.src_dev || str_casecmp(config.src_dev, "nil") == 0;
        usable = useDefault ? mediadev_get_default(&source->dev_list) != nullptr
                            : mediadev_find(&source->dev_list, config.src_dev) != nullptr;
    }
#elif defined(Q_OS_LINUX)
    if (source && qstrcmp(config.src_mod, "v4l2") == 0)
        usable = cameraAvailable(QString::fromLocal8Bit(*config.src_dev ? config.src_dev : "/dev/video0"));
#endif
    if (!usable)
        return {false, QObject::tr("未找到可用的摄像头。仍可发起仅接收视频的通话。")};
    const char *device = *config.src_dev ? config.src_dev : config.src_mod;
#ifdef Q_OS_WIN
    if (qstrcmp(config.src_mod, "dshow") == 0) {
        if (!*config.src_dev || str_casecmp(config.src_dev, "nil") == 0)
            device = mediadev_get_default(&source->dev_list)->name;
        return {true, QObject::tr("视频源：%1").arg(QString::fromUtf8(device))};
    }
#endif
    return {true, QObject::tr("视频源：%1").arg(QString::fromLocal8Bit(device))};
}
