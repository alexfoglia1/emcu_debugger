#pragma once

#include <QLabel>
#include <QPaintEvent>
#include <QPainter>

#include "emulator.h"

class MemoryWidget : public QLabel
{
    Q_OBJECT

public:
    explicit MemoryWidget(QWidget* parent = nullptr, Emulator* emulator = nullptr);
    ~MemoryWidget() override = default;

    void AttachEmulator(Emulator* emulator);
    void AttachElf(emem_elf_hdr_t* elf);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Emulator* _emulator;
    emem_elf_hdr_t* _elf;
};