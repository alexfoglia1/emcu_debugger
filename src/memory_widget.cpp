#include "memory_widget.h"

MemoryWidget::MemoryWidget(QWidget* parent, IEMCUBackend* emulator)
    : QLabel(parent)
{
    _backend = emulator;
}

void MemoryWidget::AttachBackend(IEMCUBackend* emulator)
{
    _backend = emulator;
    update();
}

void MemoryWidget::AddElf(emem_elf_hdr_t* elf)
{
    emem_elf_hdr_t* local = new emem_elf_hdr_t;
    
    local->data_base = elf->data_base;
    local->data_size = elf->data_size;
    local->text_base = elf->text_base;
    local->elf_size = elf->elf_size;

    _elf_list.push_back(local);
    update();
}

void MemoryWidget::ClearElfs()
{
    for (auto& elf : _elf_list)
    {
        delete elf;
    }

    _elf_list.clear();
    update();
}

void MemoryWidget::paintEvent(QPaintEvent* event)
{
    QLabel::paintEvent(event);

    QPainter painter(this);

    const QColor externalColor(0xFF, 0xFF, 0xFF);
    const QColor ramColor(0xFF, 0x00, 0xFF);
    const QColor stackColor(0x00, 0xFF, 0x00);

    const QColor bootloaderColor(0x00, 0xFF, 0xFF);
    const QColor ivtColor(0xFF, 0xA5, 0x00);
    const QColor addressColor(0xFF, 0xFF, 0xFF);

    const QColor textColor(0x20, 0xA0, 0x17);
    const QColor dataColor(0xFF, 0x00, 0x00);

    const QFont mFont("Consolas", 12, QFont::Bold, false);
    painter.setFont(mFont);

    const int penWidth = 2;
    const int addressOffset = 20;

    int paintX0 = penWidth;
    int paintY0 = penWidth + addressOffset;
    int paintWidth = width() - 2 * paintX0;
    int paintHeight = height() - 2 * penWidth - 2 * addressOffset;

    if (paintWidth <= 0 || paintHeight <= 0)
        return;

    painter.setPen(QPen(externalColor, penWidth));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(paintX0, paintY0, paintWidth, paintHeight);

    if (!_backend)
        return;

    const uint32_t renderMemorySize = _backend->MemoryTotalSize() - _backend->MemoryVMemSize();

    if (renderMemorySize == 0)
        return;

    paintX0 += penWidth;
    paintY0 += penWidth;
    paintWidth -= 2 * penWidth;
    paintHeight -= 2 * penWidth;

    if (paintWidth <= 0 || paintHeight <= 0)
        return;

    const int bottomY = paintY0 + paintHeight;
    const int labelY = bottomY + addressOffset;

    auto addressToX = [&](uint32_t address) -> int
        {
            return paintX0 + static_cast<int>(
                static_cast<double>(address) / renderMemorySize * paintWidth
                );
        };

    auto memoryRect = [&](uint32_t base, uint32_t size) -> QRect
        {
            const int x0 = addressToX(base);
            const int x1 = addressToX(base + size);

            return QRect(x0, paintY0, qMax(1, x1 - x0), paintHeight);
        };

    auto hexAddress = [](uint32_t address) -> QString
        {
            return "0x" + QString("%1").arg(address, 5, 16, QChar('0')).toUpper();
        };

    const QRect ramRect = memoryRect(_backend->MemoryRamBase(), _backend->MemoryRamSize());

    painter.setPen(QPen(ramColor, penWidth));
    painter.drawRect(ramRect);

    painter.drawText(ramRect.left(), labelY, "RAM");

    const QString ramEndAddress = hexAddress(_backend->MemoryRamBase() + _backend->MemoryRamSize() - 1);

    painter.drawText(ramRect.right() - painter.fontMetrics().horizontalAdvance(ramEndAddress), labelY, ramEndAddress);

    for (auto& _elf : _elf_list)
    {
        const uint32_t textSize = _elf->elf_size - _elf->data_size;
        const uint32_t dataSize = _elf->data_size;

        auto drawSegment = [&](uint32_t base,
            uint32_t size,
            const QColor& color)
            {
                if (size == 0)
                    return;

                const QRect rect = memoryRect(base, size);

                painter.fillRect(rect, color);

                const QString label = QString("%1 KiB")
                    .arg(size / 1024.0, 0, 'f', 2);

                if (painter.fontMetrics().horizontalAdvance(label) + 4
                    <= rect.width())
                {
                    painter.setPen(Qt::black);
                    painter.drawText(rect, Qt::AlignCenter, label);
                }
            };

        drawSegment(_elf->text_base, textSize, textColor);
        drawSegment(_elf->data_base, dataSize, dataColor);
    }

    const QRect bootloaderRect = memoryRect(_backend->MemoryBootloaderBase(), _backend->MemoryBootloaderSize());

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(bootloaderColor, penWidth));
    painter.drawRect(bootloaderRect);

    const QRect ivtRect = memoryRect(_backend->MemoryIvtBase(), _backend->MemoryIvtSize());

    painter.setPen(QPen(ivtColor, penWidth));
    painter.drawRect(ivtRect);


    const int appX = addressToX(_backend->MemoryAppBase() + penWidth);

    QPen appPen(addressColor, penWidth, Qt::DashLine);
    appPen.setCapStyle(Qt::FlatCap);

    painter.setPen(appPen);

    painter.drawLine(appX, paintY0, appX, bottomY);

    painter.setPen(addressColor);

    const QString bootLabel = QString("BOOT %1-%2")
        .arg(hexAddress(_backend->MemoryBootloaderBase()))
        .arg(hexAddress(
            _backend->MemoryBootloaderBase()
            + _backend->MemoryBootloaderSize() - 1
        ));

    const QString ivtLabel = QString("IVT %1-%2")
        .arg(hexAddress(_backend->MemoryIvtBase()))
        .arg(hexAddress(
            _backend->MemoryIvtBase()
            + _backend->MemoryIvtSize() - 1
        ));

    const QString appLabel = QString("APP %1")
        .arg(hexAddress(_backend->MemoryAppBase()));

    const QString reservedLabel =
        bootLabel + "   " + ivtLabel + "   " + appLabel;

    painter.drawText(paintX0, addressOffset, painter.fontMetrics().elidedText(
                reservedLabel,
                Qt::ElideRight,
                renderMemorySize - paintX0));
    
}