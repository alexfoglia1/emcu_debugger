#pragma once

#include <QLabel>
#include <QPaintEvent>
#include <QPainter>

#include "IEMCUBackend.h"

class VideoWidget : public QLabel
{
    Q_OBJECT

public:
    explicit VideoWidget(QWidget* parent = nullptr, IEMCUBackend* backend = nullptr);
    ~VideoWidget() override = default;

    void AttachEmulator(IEMCUBackend* backend);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    IEMCUBackend* _backend;
};