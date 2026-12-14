#include "videoview.h"
#include "sip/videodisplay.h"

#include <QPixmap>
#include <QVBoxLayout>

VideoView::VideoView(QWidget *parent)
    : QLabel(parent), localPreview(new QLabel), previewPanel(new QWidget(this))
{
    setText(tr("正在等待对方画面"));
    setObjectName("video");
    setAlignment(Qt::AlignCenter);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    setMinimumHeight(200);

    previewPanel->setObjectName("cameraPreview");
    previewPanel->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *layout = new QVBoxLayout(previewPanel);
    layout->setContentsMargins(5, 4, 5, 5);
    layout->setSpacing(2);
    auto *label = new QLabel(tr("本地摄像头"));
    label->setObjectName("cameraPreviewTitle");
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
    localPreview->setAlignment(Qt::AlignCenter);
    localPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    layout->addWidget(localPreview, 1);
    previewPanel->hide();
    hide();
}

void VideoView::showStream(quintptr stream)
{
    if (currentStream != stream) {
        currentStream = stream;
        setText(tr("正在等待对方画面"));
        localPreview->clear();
        previewPanel->hide();
    }
    setVisible(stream != 0);
}

void VideoView::showFrames(const VideoFrames &frames)
{
    if (!frames.remote.isNull())
        setPixmap(QPixmap::fromImage(frames.remote.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    previewPanel->setVisible(!frames.local.isNull());
    if (!frames.local.isNull()) {
        const auto preview = frames.local.mirrored(true, false);
        localPreview->setPixmap(QPixmap::fromImage(
            preview.scaled(localPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}

void VideoView::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);
    const int width = qBound(120, this->width() / 3, 245);
    const int height = width * 3 / 4 + 18;
    previewPanel->setGeometry(this->width() - width - 12, this->height() - height - 12, width, height);
}
