#include "videodisplay.h"

extern "C" {
#include <re.h>
#include <rem.h>
#include <baresip.h>
}

namespace {
// There is one Baresip core per process. Video states retain their own stream
// identity, so two calls to the same SIP address cannot share a frame.
struct QtDisplay {
    quintptr stream;
    QMutex *mutex;
    QHash<quintptr, QImage> *frames;
};
QMutex *displayMutex;
QHash<quintptr, QImage> *displayFrames;

void destroyDisplay(void *data)
{
    const auto *display = static_cast<QtDisplay *>(data);
    QMutexLocker lock(display->mutex);
    display->frames->remove(display->stream);
}

int allocateDisplay(struct vidisp_st **state, const struct vidisp *,
                    struct vidisp_prm *params, const char *, vidisp_resize_h *, void *)
{
    auto *display = static_cast<QtDisplay *>(mem_zalloc(sizeof(QtDisplay), destroyDisplay));
    if (!display)
        return ENOMEM;
    display->stream = reinterpret_cast<quintptr>(params->video);
    display->mutex = displayMutex;
    display->frames = displayFrames;
    *state = reinterpret_cast<struct vidisp_st *>(display);
    return 0;
}

int renderFrame(struct vidisp_st *state, const char *, const struct vidframe *source, uint64_t)
{
    const auto *display = reinterpret_cast<const QtDisplay *>(state);
    if (!source || !source->data[0])
        return EINVAL;
    QImage image(source->size.w, source->size.h, QImage::Format_RGB32);
    if (image.isNull() || image.bytesPerLine() > UINT16_MAX)
        return ENOMEM;

    struct vidframe destination = {};
    destination.fmt = VID_FMT_RGB32;
    destination.size = source->size;
    destination.data[0] = image.bits();
    destination.linesize[0] = static_cast<uint16_t>(image.bytesPerLine());
    vidconv(&destination, source, nullptr);
    QMutexLocker lock(display->mutex);
    display->frames->insert(display->stream, std::move(image));
    return 0;
}

} // namespace

int VideoDisplay::start()
{
    displayMutex = &mutex;
    displayFrames = &frames;
    const int error = vidisp_register(&display, baresip_vidispl(), "bareforqt",
                                      allocateDisplay, nullptr, renderFrame, nullptr);
    if (!error)
        video_set_display_override(display);
    return error;
}

void VideoDisplay::stop()
{
    video_set_display_override(nullptr);
    display = static_cast<struct vidisp *>(mem_deref(display));
    displayMutex = nullptr;
    displayFrames = nullptr;
}

QImage VideoDisplay::frame(quintptr stream)
{
    QMutexLocker lock(&mutex);
    return frames.value(stream);
}
