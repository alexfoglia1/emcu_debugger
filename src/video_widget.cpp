#include "video_widget.h"

VideoWidget::VideoWidget(QWidget* parent, IEMCUBackend* backend)
    : QLabel(parent)
{
    _backend = backend;
}

void VideoWidget::AttachEmulator(IEMCUBackend* backend)
{
    _backend = backend;
    update();
}

void VideoWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    if (!_backend)
        return;

    const uint8_t* vmem = _backend->MemoryGetVMemPtr();

    if (!vmem)
        return;

    QImage frame(vmem, 256, 256, 256 * 3, QImage::Format_BGR888);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(rect(), frame);
}