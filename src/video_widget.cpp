#include "video_widget.h"

VideoWidget::VideoWidget(QWidget* parent, Emulator* emulator)
    : QLabel(parent)
{
    _emulator = emulator;
}

void VideoWidget::AttachEmulator(Emulator* emulator)
{
    _emulator = emulator;
}

void VideoWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    QPainter painter(this);

    if (!_emulator) return;

    int vmemSize = _emulator->MemoryVMemSize();
    int hSize = static_cast<int>(sqrt(vmemSize / 3));
    int vSize = hSize; // Assuming always square

    float xScale = static_cast<float>(width()) / static_cast<float>(hSize);
    float yScale = static_cast<float>(height()) / static_cast<float>(vSize);

    if (xScale < 1) xScale = 1;
    if (yScale < 1) yScale = 1;

    for (int y = 0; y < vSize; y++)
    {
        for (int x = 0; x < hSize; x++)
        {
            int draw_x = static_cast<int>(round(x * xScale));
            int draw_y = static_cast<int>(round(y * yScale));

            QRgb color = static_cast<QRgb>(_emulator->MemoryGetVMemAt(x, y));

            painter.fillRect(draw_x, draw_y, round(xScale), round(yScale), color);
        }
    }
}