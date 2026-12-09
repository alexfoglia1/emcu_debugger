#include "memory_widget.h"

MemoryWidget::MemoryWidget(QWidget* parent, Emulator* emulator)
    : QLabel(parent)
{
    _emulator = emulator;
    _elf = nullptr;
}

void MemoryWidget::AttachEmulator(Emulator* emulator)
{
    _emulator = emulator;
    update();
}

void MemoryWidget::AttachElf(emem_elf_hdr_t* elf)
{
    _elf = elf;
    update();
}

void MemoryWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    QPainter painter(this);

    const QRgb externalColor = 0xffffff;
    const QRgb ramColor = 0xff00ff;
    const QRgb romColor = 0x00ffff;
    const QRgb stackColor = 0x00ff00;

    const QFont mFont("Consolas", 12, QFont::Bold, false);
   
    painter.setFont(mFont);

    int penWidth = 2;
    int addressOffset = 20;

    QPen p_external(QColor::fromRgb(externalColor));
    p_external.setWidth(penWidth);
    painter.setPen(p_external);

    int paintX0 = penWidth;
    int paintWidth = width() - 2 * paintX0;
    int paintHeight = height() - 2 * penWidth - 2 * addressOffset;
    int paintY0 = penWidth + addressOffset;

    painter.drawRect(paintX0, paintY0, paintWidth, paintHeight);

    if (!_emulator) return;

    int renderMemorySize = _emulator->MemoryTotalSize() - _emulator->MemoryVMemSize() - 1;

    paintX0 += penWidth;
    paintY0 += penWidth;
    paintWidth -= paintX0;
    paintHeight -= (paintY0 - addressOffset);

    QPen p_ram(QColor::fromRgb(ramColor));
    p_ram.setWidth(penWidth);
    
    painter.setPen(p_ram);

    float ramRatio = static_cast<float>(_emulator->MemoryRamSize()) / static_cast<float>(renderMemorySize);
    int ramSegmentWidth = static_cast<int>(ramRatio * paintWidth);

    painter.drawText(paintX0, addressOffset,
        "0x" + QString("%1").arg(_emulator->MemoryRamBase(), 5, 16, QChar('0')).toUpper());
    painter.drawText(paintX0, paintHeight + paintY0 + addressOffset, "RAM");
    painter.drawRect(paintX0, paintY0, ramSegmentWidth, paintHeight);
    painter.drawText(paintX0 + ramSegmentWidth - 70, paintHeight + paintY0 + addressOffset,
        "0x" + QString("%1").arg(_emulator->MemoryRamSize(), 5, 16, QChar('0')).toUpper());

    paintX0 += (ramSegmentWidth + penWidth);

    QPen p_rom(QColor::fromRgb(romColor));
    p_rom.setWidth(penWidth);
    painter.setPen(p_rom);

    float romRatio = static_cast<float>(_emulator->MemoryRomSize()) / static_cast<float>(renderMemorySize);
    int romSegmentWidth = static_cast<int>(romRatio * paintWidth);
    painter.drawText(paintX0 - penWidth - 10, addressOffset,
        "0x" + QString("%1").arg(_emulator->MemoryRomBase(), 5, 16, QChar('0')).toUpper());
    painter.drawText(paintX0, paintHeight + paintY0 + addressOffset, "ROM");
    painter.drawRect(paintX0, paintY0, romSegmentWidth, paintHeight);
#if 0
    if (_emulator->MemoryStackSize())
    {
        QPen p_stack(QColor::fromRgb(stackColor));
        p_stack.setWidth(penWidth);
        painter.setPen(p_stack);

        float stackRatio = static_cast<float>(_emulator->MemoryStackSize()) / static_cast<float>(_emulator->MemoryTotalSize());
        float stackX0Ratio = static_cast<float>(_emulator->MemoryStackBase()) / static_cast<float>(_emulator->MemoryTotalSize());
        int stackSegmentWidth = static_cast<int>(stackRatio * renderMemorySize);
        int stackSegmentX0 = paintX0 + static_cast<int>(stackX0Ratio * renderMemorySize);
        painter.drawText(stackSegmentX0 + stackSegmentWidth, paintY0 + addressOffset,
            "0x" + QString("%1").arg(_emulator->MemoryStackBase(), 5, 16, QChar('0')).toUpper() + " - " +
            "0x" + QString("%1").arg(_emulator->MemoryStackBase() + _emulator->MemoryStackSize(), 5, 16, QChar('0')).toUpper());
        painter.drawText(stackSegmentX0 + stackSegmentWidth, paintHeight + addressOffset, "STACK");
        painter.drawRect(stackSegmentX0, paintY0, stackSegmentWidth, paintHeight);
    }
#endif
    if (_elf)
    {
        const QRgb textColor = 0xffff00;
        const QRgb dataColor = 0xff0000;
        QPen p_text;
        p_text.setColor(textColor);
        QPen p_data;
        p_data.setColor(dataColor);

        uint32_t text_base = _elf->text_base;
        uint32_t data_base = _elf->data_base;

        uint32_t text_end = _elf->text_base + (_elf->elf_size - _elf->data_size);
        uint32_t data_end = _elf->data_base + _elf->data_size;

        float textX0ratio = static_cast<float>(text_base) / static_cast<float>(renderMemorySize);
        float dataX0ratio = static_cast<float>(data_base) / static_cast<float>(renderMemorySize);
        float textRatio = static_cast<float>(text_end - text_base) / static_cast<float>(renderMemorySize);
        float dataRatio = static_cast<float>(data_end - data_base) / static_cast<float>(renderMemorySize);
        uint32_t textSegmentX0 = static_cast<int>(textX0ratio * paintWidth);
        uint32_t dataSegmentX0 = static_cast<int>(dataX0ratio * paintWidth);
        uint32_t textSegmentWidth = static_cast<int>(textRatio * paintWidth);
        uint32_t dataSegmentWidth = static_cast<int>(dataRatio * paintWidth);

        if (textSegmentWidth == 0)
            textSegmentWidth = 1;
        if (dataSegmentWidth == 0)
            dataSegmentWidth = 1;

        painter.setPen(p_text);
        painter.fillRect(penWidth + textSegmentX0, paintY0, textSegmentWidth, paintHeight, textColor);
        painter.drawText(
            QRect(text_base * renderMemorySize, paintY0, textSegmentWidth, paintHeight),
            Qt::AlignCenter,
            QString("%1 KiB")
            .arg((text_end - text_base) / 1024.f, 0, 'f', 2)
        );

        painter.setPen(p_data);
        painter.fillRect(dataSegmentX0, paintY0, dataSegmentWidth, paintHeight, dataColor);
        painter.drawText(
            QRect(text_base * renderMemorySize, paintY0, dataSegmentWidth, paintHeight),
            Qt::AlignCenter,
            QString("%1 KiB")
            .arg(_elf->data_size / 1024.f, 0, 'f', 2)
        );
    }
}