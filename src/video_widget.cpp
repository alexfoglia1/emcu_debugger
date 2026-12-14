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
    const uint8_t* palette = _backend->MemoryGetPalettePtr();

    if (!vmem || !palette)
        return;

    QImage frame(vmem, 320, 240, 320, QImage::Format_Indexed8);

    QVector<QRgb> colors(256);

    for (int i = 0; i < 256; i++)
    {
        const uint16_t color =
            palette[i * 2] | (palette[i * 2 + 1] << 8);

        const int r = ((color >> 8) & 0xF) * 17;
        const int g = ((color >> 4) & 0xF) * 17;
        const int b = (color & 0xF) * 17;

        colors[i] = qRgb(r, g, b);
    }

    frame.setColorTable(colors);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(rect(), frame);
}