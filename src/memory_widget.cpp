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

void MemoryWidget::AddElf(emem_elf_hdr_t* elf, const QString& elfName)
{
    emem_elf_hdr_t* local = new emem_elf_hdr_t;
    
    local->data_base = elf->data_base;
    local->data_size = elf->data_size;
    local->text_base = elf->text_base;
    local->elf_size = elf->elf_size;

    _elf_list.push_back({ local, elfName });
    update();
}

void MemoryWidget::ClearElfs()
{
    for (auto& elf : _elf_list)
    {
        delete elf.first;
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
    const QColor dataColor(0xA0, 0x20, 0x10);
    const QColor textColorIntersection(0x10, 0xC0, 0x07);
    const QColor dataColorIntersection(0xC0, 0x10, 0x07);

    const QFont mFont("Consolas", 12, QFont::Bold, false);
    painter.setFont(mFont);

    const int penWidth = 2;
    const int addressOffset = 20;

    int paintX0 = penWidth;
    int paintY0 = penWidth + addressOffset;
    int paintWidth = width() - 2 * paintX0;
    int paintHeight = height() / 2 - 2 * penWidth - 2 * addressOffset;

    if (paintWidth <= 0 || paintHeight <= 0)
        return;

    painter.setPen(QPen(externalColor, penWidth));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(paintX0, paintY0, paintWidth, paintHeight);
    painter.drawRect(paintX0, paintY0 + height() / 2, paintWidth, paintHeight);

    if (!_backend)
        return;

    const uint32_t renderMemorySize = _backend->MemoryRamSize();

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

    auto addressToX = [&](uint32_t address,
        uint32_t memoryBase,
        uint32_t memorySize) -> int
        {
            return paintX0 + static_cast<int>(
                static_cast<double>(address - memoryBase)
                / memorySize * paintWidth
                );
        };

    auto memoryRect = [&](uint32_t base,
        uint32_t size,
        int y) -> QRect
        {
            const bool isSDRam = base >= _backend->MemorySDRamBase();

            const uint32_t memoryBase = isSDRam
                ? _backend->MemorySDRamBase()
                : _backend->MemoryRamBase();

            const uint32_t memorySize = isSDRam
                ? _backend->MemorySDRamSize()
                : _backend->MemoryRamSize();

            if (memorySize == 0 || size == 0)
                return QRect();

            const int x0 = addressToX(base, memoryBase, memorySize);
            const int x1 = addressToX(base + size, memoryBase, memorySize);

            return QRect(x0, y, qMax(1, x1 - x0), paintHeight);
        };

    auto hexAddress = [](uint32_t address) -> QString
        {
            return "0x" + QString("%1")
                .arg(address, 8, 16, QChar('0'))
                .toUpper();
        };

    const QRect ramRect = memoryRect(_backend->MemoryRamBase(), _backend->MemoryRamSize(), paintY0);
    const QRect sdramRect = memoryRect(_backend->MemorySDRamBase(), _backend->MemorySDRamSize(), paintY0 + height() / 2);

    painter.setPen(QPen(ramColor, penWidth));
    painter.drawRect(ramRect);

    painter.drawText(ramRect.right() - painter.fontMetrics().horizontalAdvance("RAM"), ramRect.top() - 4, "RAM");

    const QString ramEndAddress = hexAddress(_backend->MemoryRamBase() + _backend->MemoryRamSize() - 1);

    painter.drawText(ramRect.right() - painter.fontMetrics().horizontalAdvance(ramEndAddress), labelY, ramEndAddress);

    painter.setPen(QPen(ramColor, penWidth));
    painter.drawRect(sdramRect);

    painter.drawText(sdramRect.right() - painter.fontMetrics().horizontalAdvance("SDRAM"), sdramRect.top() - 4, "SDRAM");

    const QString sdramEndAddress = hexAddress(_backend->MemorySDRamBase() + _backend->MemorySDRamSize() - 1);
    const QString sdramBaseAddress = hexAddress(_backend->MemorySDRamBase());

    painter.drawText(sdramRect.left(), height() / 2 + labelY, sdramBaseAddress);
    painter.drawText(sdramRect.right() - painter.fontMetrics().horizontalAdvance(sdramEndAddress), height() / 2 + labelY, sdramEndAddress);

    QList<QPair<QRect, QString>> _textRects;
    QList<QPair<QRect, QString>> _dataRects;

    struct RectIntersection
    {
        bool intersects;
        QRect intersected;
    };

    auto rect_intersects_any = [](const QPair<QRect, QString>& rect, const QList<QPair<QRect, QString>>& rects)->RectIntersection { 

        for (auto& curRect : rects)
        {
            if (rect.first.intersects(curRect.first) && rect.second != curRect.second)
            {
                return { true, rect.first.intersected(curRect.first)};
            }
        }
        
        return { false, QRect()};
    };

    for (auto& elfPair : _elf_list)
    {
        emem_elf_hdr_t* _elf = elfPair.first;
        QString elfName = elfPair.second;

        auto drawSegment = [&](uint32_t size,
            const QRect& rect,
            const QColor& color,
            RectIntersection& intersection,
            const QColor& colorIntersection)
            {
                if (size == 0)
                    return;

                painter.fillRect(rect, color);
                if (intersection.intersects)
                {
                    painter.fillRect(intersection.intersected, colorIntersection);
                }

                const QString label = QString("%1 KiB")
                    .arg(size / 1024.0, 0, 'f', 2);

                if (painter.fontMetrics().horizontalAdvance(label) + 4
                    <= rect.width())
                {
                    painter.setPen(Qt::black);
                    painter.drawText(rect, Qt::AlignCenter, label);
                }
            };

        const uint32_t textSize = _elf->elf_size - _elf->data_size;
        const uint32_t dataSize = _elf->data_size;

        const QRect textRect = _elf->text_base < _backend->MemorySDRamBase() ? memoryRect(_elf->text_base, textSize, paintY0) : memoryRect(_elf->text_base, textSize, height() / 2 + paintY0);
        const QRect dataRect = _elf->data_base < _backend->MemorySDRamBase() ? memoryRect(_elf->data_base, dataSize, paintY0) : memoryRect(_elf->data_base, dataSize, height() / 2 + paintY0);

        RectIntersection textIntersection = rect_intersects_any({ textRect, elfPair.second }, _textRects);
        RectIntersection dataIntersection = rect_intersects_any({ dataRect, elfPair.second }, _dataRects);

        drawSegment(dataSize, dataRect, dataColor, dataIntersection, dataColorIntersection);
        drawSegment(textSize, textRect, textColor, textIntersection, textColorIntersection);

        _textRects.push_back({ textRect, elfPair.second });
        _dataRects.push_back({ dataRect, elfPair.second });
    }

    const QRect bootloaderRect = memoryRect(_backend->MemoryBootloaderBase(), _backend->MemoryBootloaderSize(), paintY0);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(bootloaderColor, penWidth));
    painter.drawRect(bootloaderRect);

    const QRect ivtRect = memoryRect(_backend->MemoryIvtBase(), _backend->MemoryIvtSize(), paintY0);

    painter.setPen(QPen(ivtColor, penWidth));
    painter.drawRect(ivtRect);


    const int appX = addressToX(
        _backend->MemoryAppBase(),
        _backend->MemoryRamBase(),
        _backend->MemoryRamSize()
    );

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