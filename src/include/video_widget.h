#pragma once

#include <QLabel>
#include <QPaintEvent>
#include <QPainter>

#include "emulator.h"

class VideoWidget : public QLabel
{
    Q_OBJECT

public:
    explicit VideoWidget(QWidget* parent = nullptr, Emulator* emulator = nullptr);
    ~VideoWidget() override = default;

    void AttachEmulator(Emulator* emulator);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Emulator* _emulator;
};