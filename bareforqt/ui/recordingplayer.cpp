#include "recordingplayer.h"

#include <QtWidgets>
#include <QLibrary>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

namespace {
struct libvlc_instance_t;
struct libvlc_media_t;
struct libvlc_media_player_t;

// Bind the LibVLC 3 ABI at runtime so playback requires no VLC development packages.
struct Vlc {
    QLibrary library{QStringLiteral("vlc"), 5};
    libvlc_instance_t *(*create)(int, const char *const *) = nullptr;
    void (*release)(libvlc_instance_t *) = nullptr;
    libvlc_media_t *(*mediaFromPath)(libvlc_instance_t *, const char *) = nullptr;
    void (*releaseMedia)(libvlc_media_t *) = nullptr;
    libvlc_media_player_t *(*createPlayer)(libvlc_media_t *) = nullptr;
    void (*releasePlayer)(libvlc_media_player_t *) = nullptr;
    int (*play)(libvlc_media_player_t *) = nullptr;
    void (*stop)(libvlc_media_player_t *) = nullptr;
    void (*pause)(libvlc_media_player_t *, int) = nullptr;
    int (*state)(libvlc_media_player_t *) = nullptr;
    int (*seekable)(libvlc_media_player_t *) = nullptr;
    int64_t (*length)(libvlc_media_player_t *) = nullptr;
    int64_t (*time)(libvlc_media_player_t *) = nullptr;
    void (*seek)(libvlc_media_player_t *, int64_t) = nullptr;
    int (*rate)(libvlc_media_player_t *, float) = nullptr;
    void (*setWindow)(libvlc_media_player_t *, uint32_t) = nullptr;

    template <typename T>
    bool bind(T &function, const char *name)
    {
        function = reinterpret_cast<T>(library.resolve(name));
        return function != nullptr;
    }

    bool load()
    {
        return bind(create, "libvlc_new") && bind(release, "libvlc_release")
            && bind(mediaFromPath, "libvlc_media_new_path") && bind(releaseMedia, "libvlc_media_release")
            && bind(createPlayer, "libvlc_media_player_new_from_media")
            && bind(releasePlayer, "libvlc_media_player_release")
            && bind(play, "libvlc_media_player_play") && bind(stop, "libvlc_media_player_stop")
            && bind(pause, "libvlc_media_player_set_pause") && bind(state, "libvlc_media_player_get_state")
            && bind(seekable, "libvlc_media_player_is_seekable")
            && bind(length, "libvlc_media_player_get_length") && bind(time, "libvlc_media_player_get_time")
            && bind(seek, "libvlc_media_player_set_time") && bind(rate, "libvlc_media_player_set_rate");
    }
};

enum VlcState { Playing = 3, Paused = 4, Stopped = 5, Ended = 6, Error = 7 };

QString mediaTime(qint64 milliseconds)
{
    const auto seconds = qMax<qint64>(0, milliseconds / 1000);
    return QStringLiteral("%1:%2:%3").arg(seconds / 3600, 2, 10, QLatin1Char('0'))
        .arg(seconds / 60 % 60, 2, 10, QLatin1Char('0'))
        .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

class PlaybackSlider : public QSlider {
public:
    PlaybackSlider() : QSlider(Qt::Horizontal) {}

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            QStyleOptionSlider option;
            initStyleOption(&option);
            const auto handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
            const auto groove = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
            if (!handle.contains(event->position().toPoint())) {
                const int offset = event->position().toPoint().x() - groove.x() - handle.width() / 2;
                setValue(QStyle::sliderValueFromPosition(minimum(), maximum(), offset,
                    qMax(0, groove.width() - handle.width()), option.upsideDown));
                event->accept();
                return;
            }
        }
        QSlider::mousePressEvent(event);
    }
};

class RecordingPlayer : public QDialog {
public:
    explicit RecordingPlayer(QWidget *parent) : QDialog(parent)
    {
        setAttribute(Qt::WA_DeleteOnClose);
    }

    ~RecordingPlayer() override
    {
        if (player) {
            api.stop(player);
            api.releasePlayer(player);
        }
        if (instance)
            api.release(instance);
    }

    bool open(const QString &path, bool video)
    {
        if (!api.load())
            return false;
        QVector<const char *> options{"--no-video-title-show", "--no-media-library"};
        const bool embedVideo = video && QGuiApplication::platformName() == QStringLiteral("xcb");
        if (video) {
            // The recorder writes H.264, and some OpenMAX decoders reject its frame sizes.
            options << "--codec=faad,avcodec" << "--avcodec-hw=none" << "--avcodec-codec=h264";
            if (embedVideo)
                options << "--vout=xcb_x11";
        }
        instance = api.create(options.size(), options.constData());
        if (!instance)
            return false;
        auto *media = api.mediaFromPath(instance, QFile::encodeName(path).constData());
        if (!media)
            return false;
        player = api.createPlayer(media);
        api.releaseMedia(media);
        if (!player)
            return false;

        setWindowTitle(video ? tr("播放录像") : tr("播放录音"));
        auto *layout = new QVBoxLayout(this);
        auto *filename = new QLabel(QFileInfo(path).fileName());
        filename->setTextFormat(Qt::PlainText);
        filename->setWordWrap(true);
        layout->addWidget(filename);
        if (embedVideo && api.bind(api.setWindow, "libvlc_media_player_set_xwindow")) {
            auto *picture = new QWidget;
            picture->setObjectName("recordingVideo");
            picture->setStyleSheet(QStringLiteral("background: #132344;"));
            picture->setMinimumSize(320, 180);
            layout->addWidget(picture, 1);
            api.setWindow(player, static_cast<uint32_t>(picture->winId()));
        }

        progress = new PlaybackSlider;
        progress->setAccessibleName(tr("播放进度"));
        progress->setRange(0, 0);
        progress->setTracking(false);
        progress->setSingleStep(1000);
        progress->setPageStep(10000);
        layout->addWidget(progress);
        clock = new QLabel;
        layout->addWidget(clock);
        auto *controls = new QHBoxLayout;
        toggle = new QPushButton(tr("暂停"));
        back = new QPushButton(tr("后退 10 秒"));
        forward = new QPushButton(tr("快进 10 秒"));
        speed = new QComboBox;
        speed->setAccessibleName(tr("播放速度"));
        for (double rate : {0.5, 1.0, 1.25, 1.5, 2.0})
            speed->addItem(tr("%1×").arg(rate), rate);
        speed->setCurrentIndex(1);
        controls->addWidget(toggle);
        controls->addWidget(back);
        controls->addWidget(forward);
        controls->addStretch();
        controls->addWidget(speed);
        layout->addLayout(controls);
        resize(video ? 760 : 500, video ? 480 : sizeHint().height());

        connect(toggle, &QPushButton::clicked, this, [this] {
            const int state = api.state(player);
            if (state == Playing || state == Paused) {
                api.pause(player, state == Playing);
            } else if (state == Ended || state == Stopped) {
                restartFrom(0);
            }
        });
        connect(progress, &QSlider::valueChanged, this, [this](int position) {
            seekTo(position);
        });
        connect(progress, &QSlider::sliderMoved, this, [this](int position) {
            updateClock(position);
        });
        connect(back, &QPushButton::clicked, this, [this] { seekTo(api.time(player) - 10000); });
        connect(forward, &QPushButton::clicked, this, [this] { seekTo(api.time(player) + 10000); });
        connect(speed, &QComboBox::currentIndexChanged, this, [this] {
            const int state = api.state(player);
            if (state == Playing || state == Paused)
                api.rate(player, speed->currentData().toFloat());
        });

        if (api.play(player) != 0)
            return false;
        auto *timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &RecordingPlayer::refresh);
        timer->start(200);
        refresh();
        return true;
    }

private:
    void restartFrom(qint64 position)
    {
        // LibVLC 3 can keep the finished input attached until it is stopped.
        api.stop(player);
        api.rate(player, speed->currentData().toFloat());
        resumePosition = position;
        if (api.play(player) != 0) {
            resumePosition.reset();
            QMessageBox::warning(this, tr("无法播放"), tr("无法重新播放此录制文件。"));
        }
        refresh();
    }

    void seekTo(qint64 position)
    {
        const auto bounded = std::clamp<qint64>(position, 0, progress->maximum());
        const int state = api.state(player);
        if (state == Ended || state == Stopped) {
            restartFrom(bounded);
        } else {
            api.seek(player, bounded);
            updateClock(bounded);
        }
    }

    void updateClock(qint64 position)
    {
        clock->setText(tr("%1 / %2").arg(mediaTime(position), mediaTime(progress->maximum())));
    }

    void refresh()
    {
        const int state = api.state(player);
        const bool canSeek = api.seekable(player) != 0;
        const bool finished = state == Ended || state == Stopped;
        if (resumePosition && state == Playing && (*resumePosition == 0 || canSeek)) {
            if (*resumePosition > 0)
                api.seek(player, *resumePosition);
            resumePosition.reset();
        } else if (state == Error) {
            resumePosition.reset();
        }
        progress->setEnabled(canSeek || (finished && progress->maximum() > 0));
        back->setEnabled(canSeek);
        forward->setEnabled(canSeek);
        speed->setEnabled(state == Playing || state == Paused || finished);
        toggle->setEnabled(state == Playing || state == Paused || finished);
        toggle->setText(state == Playing ? tr("暂停") : finished ? tr("重新播放") : tr("播放"));
        if (state == Error) {
            clock->setText(tr("无法播放此录制文件。"));
        } else if (!progress->isSliderDown()) {
            const QSignalBlocker block(progress);
            const auto length = api.length(player);
            if (length > 0)
                progress->setMaximum(qMin<qint64>(length, std::numeric_limits<int>::max()));
            const auto position = std::clamp<qint64>(api.time(player), 0, progress->maximum());
            progress->setValue(resumePosition.value_or(state == Ended ? progress->maximum() : position));
            updateClock(progress->value());
        }
    }

    Vlc api;
    libvlc_instance_t *instance = nullptr;
    libvlc_media_player_t *player = nullptr;
    std::optional<qint64> resumePosition;
    QSlider *progress;
    QLabel *clock;
    QPushButton *toggle, *back, *forward;
    QComboBox *speed;
};
} // namespace

void showRecordingPlayer(QWidget *parent, const QString &path, bool video)
{
    auto dialog = std::make_unique<RecordingPlayer>(parent);
    if (!dialog->open(path, video)) {
        QMessageBox::warning(parent, QObject::tr("无法播放"),
            QObject::tr("无法启动播放器，请检查 VLC 3 运行库和媒体组件是否已安装。"));
        return;
    }
    dialog.release()->show();
}
