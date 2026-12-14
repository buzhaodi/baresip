#include "videodisplay.h"
#include <QHash>
#include <QMutex>

extern "C" {
#include <re.h>
#include <rem.h>
#include <baresip.h>
}

namespace {
// The display and encoder filter are registered in the single Baresip core.
// Each callback uses its own stream's identity, including simultaneous calls.
struct PreviewFrame {
    QImage image;
    uint64_t capturedAt;
};

QMutex frameMutex;
QHash<quintptr, QImage> remoteFrames;
QHash<quintptr, PreviewFrame> localFrames;

QImage convertFrame(const struct vidframe *source)
{
    if (!source || !source->data[0])
        return {};
    QImage image(source->size.w, source->size.h, QImage::Format_RGB32);
    if (image.isNull() || image.bytesPerLine() > UINT16_MAX)
        return {};

    struct vidframe destination = {};
    destination.fmt = VID_FMT_RGB32;
    destination.size = source->size;
    destination.data[0] = image.bits();
    destination.linesize[0] = static_cast<uint16_t>(image.bytesPerLine());
    vidconv(&destination, source, nullptr);
    return image;
}

struct QtDisplay {
    quintptr stream;
};

void destroyDisplay(void *data)
{
    const auto *display = static_cast<QtDisplay *>(data);
    QMutexLocker lock(&frameMutex);
    remoteFrames.remove(display->stream);
}

int allocateDisplay(struct vidisp_st **state, const struct vidisp *,
                    struct vidisp_prm *params, const char *, vidisp_resize_h *, void *)
{
    auto *display = static_cast<QtDisplay *>(mem_zalloc(sizeof(QtDisplay), destroyDisplay));
    if (!display)
        return ENOMEM;
    display->stream = reinterpret_cast<quintptr>(params->video);
    *state = reinterpret_cast<struct vidisp_st *>(display);
    return 0;
}

int renderFrame(struct vidisp_st *state, const char *, const struct vidframe *source, uint64_t)
{
    auto image = convertFrame(source);
    if (image.isNull())
        return 0;
    const auto *display = reinterpret_cast<const QtDisplay *>(state);
    QMutexLocker lock(&frameMutex);
    remoteFrames.insert(display->stream, std::move(image));
    return 0;
}

struct PreviewState {
    struct vidfilt_enc_st filter;
    quintptr stream;
    uint64_t capturedAt;
};

void destroyPreview(void *data)
{
    auto *state = static_cast<PreviewState *>(data);
    list_unlink(&state->filter.le);
    QMutexLocker lock(&frameMutex);
    localFrames.remove(state->stream);
}

int allocatePreview(struct vidfilt_enc_st **out, void **, const struct vidfilt *,
                    struct vidfilt_prm *, const struct video *video)
{
    if (*out)
        return 0;
    auto *state = static_cast<PreviewState *>(mem_zalloc(sizeof(PreviewState), destroyPreview));
    if (!state)
        return ENOMEM;
    state->stream = reinterpret_cast<quintptr>(video);
    *out = &state->filter;
    return 0;
}

int previewFrame(struct vidfilt_enc_st *filter, struct vidframe *source, uint64_t *)
{
    auto *state = reinterpret_cast<PreviewState *>(filter);
    const auto now = tmr_jiffies();
    // The small preview needs fewer frames than the remote display.
    if (now - state->capturedAt < 80)
        return 0;

    auto image = convertFrame(source);
    if (!image.isNull()) {
        auto thumbnail = image.scaled(320, 240, Qt::KeepAspectRatio, Qt::FastTransformation);
        state->capturedAt = now;
        QMutexLocker lock(&frameMutex);
        localFrames.insert(state->stream, {std::move(thumbnail), now});
    }
    return 0;
}

struct vidfilt previewFilter = {};

} // namespace

int VideoDisplay::start()
{
    const int error = vidisp_register(&display, baresip_vidispl(), "bareforqt",
                                      allocateDisplay, nullptr, renderFrame, nullptr);
    if (!error) {
        video_set_display_override(display);
        previewFilter.name = "bareforqt_preview";
        previewFilter.encupdh = allocatePreview;
        previewFilter.ench = previewFrame;
        vidfilt_register(baresip_vidfiltl(), &previewFilter);
    }
    return error;
}

void VideoDisplay::stop()
{
    if (display) {
        vidfilt_unregister(&previewFilter);
        video_set_display_override(nullptr);
        display = static_cast<struct vidisp *>(mem_deref(display));
    }
    QMutexLocker lock(&frameMutex);
    remoteFrames.clear();
    localFrames.clear();
}

VideoFrames VideoDisplay::framesFor(quintptr stream)
{
    QMutexLocker lock(&frameMutex);
    const auto found = localFrames.constFind(stream);
    const auto now = tmr_jiffies();
    return {remoteFrames.value(stream), found != localFrames.cend() && now - found->capturedAt < 1500
                                     ? found->image : QImage()};
}
