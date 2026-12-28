#pragma once

#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QList>

#include "IEMCUBackend.h"

class MemoryWidget : public QLabel
{
    Q_OBJECT

public:
    explicit MemoryWidget(QWidget* parent = nullptr, IEMCUBackend* backend = nullptr);
    ~MemoryWidget() override = default;

    void AttachBackend(IEMCUBackend* backend);
    void AddElf(emem_elf_hdr_t* elf, const QString& elfName);
    void ClearElfs();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    IEMCUBackend* _backend;
    QList<QPair<emem_elf_hdr_t*, QString>> _elf_list;
};