#include "video_widget.h"

VideoWidget::VideoWidget(QWidget* parent, Emulator* emulator)
    : QLabel(parent)
{
    _emulator = emulator;
}

void VideoWidget::AttachEmulator(Emulator* emulator)
{
    _emulator = emulator;
    update();
}

void VideoWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    if (!_emulator)
        return;

    const uint8_t* vmem = _emulator->MemoryGetVMemPtr();

    if (!vmem)
        return;

    QImage frame(vmem, 256, 256, 256 * 3, QImage::Format_BGR888);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(rect(), frame);
}