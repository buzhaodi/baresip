#pragma once
#include <QLabel>

struct VideoFrames;

class VideoView : public QLabel {
public:
    explicit VideoView(QWidget *parent = nullptr);
    void showStream(quintptr stream);
    quintptr stream() const { return currentStream; }
    void showFrames(const VideoFrames &frames);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QLabel *localPreview;
    QWidget *previewPanel;
    quintptr currentStream = 0;
};
