#pragma once
#include <QImage>
#include <QLabel>

class VideoView : public QLabel {
public:
    explicit VideoView(QWidget *parent = nullptr);
    void showStream(quintptr stream);
    quintptr stream() const { return currentStream; }
    void showFrame(const QImage &frame);

private:
    quintptr currentStream = 0;
};
