#include "videoview.h"
#include <QPixmap>

VideoView::VideoView(QWidget *parent) : QLabel(parent)
{
    setText(tr("正在等待对方画面"));
    setObjectName("video");
    setAlignment(Qt::AlignCenter);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    setMinimumHeight(200);
    hide();
}

void VideoView::showStream(quintptr stream)
{
    if (currentStream != stream) {
        currentStream = stream;
        setText(tr("正在等待对方画面"));
    }
    setVisible(stream != 0);
}

void VideoView::showFrame(const QImage &frame)
{
    if (!frame.isNull())
        setPixmap(QPixmap::fromImage(frame.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}
