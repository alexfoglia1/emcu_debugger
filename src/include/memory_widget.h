#pragma once

#include <QLabel>
#include <QPaintEvent>
#include <QPainter>

#include "IEMCUBackend.h"

class MemoryWidget : public QLabel
{
    Q_OBJECT

public:
    explicit MemoryWidget(QWidget* parent = nullptr, IEMCUBackend* backend = nullptr);
    ~MemoryWidget() override = default;

    void AttachBackend(IEMCUBackend* backend);
    void AttachElf(emem_elf_hdr_t* elf);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    IEMCUBackend* _backend;
    emem_elf_hdr_t* _elf;
};