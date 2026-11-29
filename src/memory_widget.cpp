#include "memory_widget.h"

MemoryWidget::MemoryWidget(QWidget* parent, Emulator* emulator)
    : QLabel(parent)
{
    _emulator = emulator;
}

void MemoryWidget::AttachEmulator(Emulator* emulator)
{
    _emulator = emulator;
    update();
}

void MemoryWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    QPainter painter(this);

    const QRgb externalColor = 0xffffff;
    const QRgb textColor = 0xff00ff;
    const QRgb dataColor = 0x00ffff;
    const QRgb stackColor = 0x00ff00;
    const QRgb heapColor = 0xffff00;

    const QFont mFont("Consolas", 12, QFont::Bold, false);
   
    painter.setFont(mFont);

    int penWidth = 2;
    int addressOffset = 20;

    int textX0 = 0;
    int dataX0 = 0;

    QPen p_external(QColor::fromRgb(externalColor));
    p_external.setWidth(penWidth);
    painter.setPen(p_external);

    int paintX0 = penWidth;
    int paintWidth = width() - 2 * paintX0;
    int paintHeight = height() - 2 * penWidth - 2 * addressOffset;
    int paintY0 = penWidth + addressOffset;

    painter.drawRect(paintX0, paintY0, paintWidth, paintHeight);

    if (!_emulator) return;

    int renderMemorySize = _emulator->MemoryTotalSize() - _emulator->MemoryVMemSize();

    paintX0 += penWidth;
    paintY0 += penWidth;
    paintWidth -= paintX0;
    paintHeight -= (paintY0 - addressOffset);

    QPen p_text(QColor::fromRgb(textColor));
    p_text.setWidth(penWidth);
    
    painter.setPen(p_text);

    float textRatio = static_cast<float>(_emulator->MemoryTextSize()) / static_cast<float>(renderMemorySize);
    int textSegmentWidth = static_cast<int>(textRatio * paintWidth);

    painter.drawText(paintX0, addressOffset,
        "0x" + QString("%1").arg(_emulator->MemoryTextBase(), 5, 16, QChar('0')).toUpper());
    painter.drawText(paintX0, paintHeight + paintY0 + addressOffset, "TEXT");
    painter.drawRect(paintX0, paintY0, textSegmentWidth, paintHeight);

    textX0 = paintX0;
    paintX0 += (textSegmentWidth + penWidth);

    QPen p_data(QColor::fromRgb(dataColor));
    p_data.setWidth(penWidth);
    painter.setPen(p_data);

    float dataRatio = static_cast<float>(_emulator->MemoryDataSize()) / static_cast<float>(renderMemorySize);
    int dataSegmentWidth = static_cast<int>(dataRatio * paintWidth);
    painter.drawText(paintX0 - penWidth, addressOffset,
        "0x" + QString("%1").arg(_emulator->MemoryDataBase(), 5, 16, QChar('0')).toUpper());
    painter.drawText(paintX0, paintHeight + paintY0 + addressOffset, "DATA");
    painter.drawRect(paintX0, paintY0, dataSegmentWidth, paintHeight);

    if (_emulator->MemoryStackSize())
    {
        QPen p_stack(QColor::fromRgb(stackColor));
        p_stack.setWidth(penWidth);
        painter.setPen(p_stack);

        float stackRatio = static_cast<float>(_emulator->MemoryStackSize()) / static_cast<float>(_emulator->MemoryDataSize());
        float stackX0Ratio = static_cast<float>(_emulator->MemoryStackBase() - _emulator->MemoryDataBase()) / static_cast<float>(_emulator->MemoryDataSize());
        int stackSegmentWidth = static_cast<int>(stackRatio * dataSegmentWidth);
        int stackSegmentX0 = paintX0 + static_cast<int>(stackX0Ratio * dataSegmentWidth);
        painter.drawText(stackSegmentX0 + stackSegmentWidth, paintY0 + addressOffset,
            "0x" + QString("%1").arg(_emulator->MemoryStackBase(), 5, 16, QChar('0')).toUpper() + " - " +
            "0x" + QString("%1").arg(_emulator->MemoryStackBase() + _emulator->MemoryStackSize(), 5, 16, QChar('0')).toUpper());
        painter.drawText(stackSegmentX0 + stackSegmentWidth, paintHeight + addressOffset, "STACK");
        painter.drawRect(stackSegmentX0, paintY0, stackSegmentWidth, paintHeight);
    }

    if (_emulator->MemoryHeapSize())
    {
        QPen p_heap(QColor::fromRgb(heapColor));
        p_heap.setWidth(penWidth);
        painter.setPen(p_heap);

        float heapRatio = static_cast<float>(_emulator->MemoryHeapSize()) / static_cast<float>(_emulator->MemoryDataSize());
        float heapX0Ratio = static_cast<float>(_emulator->MemoryHeapBase() - _emulator->MemoryDataBase()) / static_cast<float>(_emulator->MemoryDataSize());
        int heapSegmentWidth = static_cast<int>(heapRatio * dataSegmentWidth);
        int heapSegmentX0 = paintX0 + static_cast<int>(heapX0Ratio * dataSegmentWidth);
        painter.drawText(heapSegmentX0 + heapSegmentWidth - 160, paintY0 + addressOffset,
            "0x" + QString("%1").arg(_emulator->MemoryHeapBase(), 5, 16, QChar('0')).toUpper() + " - " +
            "0x" + QString("%1").arg(_emulator->MemoryHeapBase() + _emulator->MemoryHeapSize(), 5, 16, QChar('0')).toUpper());
        painter.drawText(heapSegmentX0 + heapSegmentWidth - 60, paintHeight + addressOffset, "HEAP");
        painter.drawRect(heapSegmentX0, paintY0, heapSegmentWidth, paintHeight);
    }

    dataX0 = paintX0;
    paintX0 += (dataSegmentWidth + penWidth);

    painter.setPen(p_external);

    QString memorySize = "0x" + QString("%1").arg(renderMemorySize, 5, 16, QChar('0')).toUpper();
    painter.drawText(paintWidth - 60, addressOffset, memorySize);

    float elfTextRatio = 1.0f - (static_cast<float>(_emulator->MemoryTextFree() / static_cast<float>(_emulator->MemoryTextSize())));
    float elfTextSize = (elfTextRatio * _emulator->MemoryTextSize());

    int elfTextWidth = static_cast<int>(elfTextRatio * textSegmentWidth);
    painter.fillRect(textX0, paintY0, elfTextWidth, paintHeight, textColor);
    painter.drawText(
        QRect(textX0, paintY0, textSegmentWidth, paintHeight),
        Qt::AlignCenter,
        QString("%1 KiB/%2 KiB")
        .arg(elfTextSize / 1024.f, 0, 'f', 2)
        .arg(static_cast<float>(_emulator->MemoryTextSize()) / 1024.f, 0, 'f', 2)
    );

    float elfDataRatio = 1.0f - (static_cast<float>(_emulator->MemoryDataFree() / static_cast<float>(_emulator->MemoryDataSize())));
    float elfDataSize = (elfDataRatio * _emulator->MemoryDataSize());

    int elfDataWidth = static_cast<int>(elfDataRatio * dataSegmentWidth);
    painter.fillRect(dataX0, paintY0, elfDataWidth, paintHeight, dataColor);
    painter.drawText(
        QRect(dataX0, paintY0, dataSegmentWidth, paintHeight),
        Qt::AlignCenter,
        QString("%1 KiB/%2 KiB (%3 KiB stack)")
        .arg(elfDataSize / 1024.f, 0, 'f', 2)
        .arg(static_cast<float>(_emulator->MemoryDataSize()) / 1024.f, 0, 'f', 2)
        .arg(static_cast<float>(_emulator->MemoryStackSize()) / 1024.f, 0, 'f', 2)
    );
}