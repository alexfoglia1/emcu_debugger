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

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Emulator* _emulator;
};