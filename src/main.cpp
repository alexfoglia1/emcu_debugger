#include <QApplication>
#include <QWidget>
#include <QTimer>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QByteArray>

#include "ui_emulator.h"



static void setTextIfDifferent(QLineEdit* lineEdit, QString newText, int blinkDelayMillis)
{
    QString currentText = lineEdit->text();

    if (currentText.compare(newText) != 0)
    {
        lineEdit->setText(newText);
        lineEdit->setStyleSheet("font: 12pt \"Consolas\"; background: #00ff00");

        QTimer::singleShot(blinkDelayMillis, [lineEdit]() {
            lineEdit->setStyleSheet("font: 12pt \"Consolas\"");
        });
    }
}

static void initTableWidget(QTableWidget* widget, int columnCount, QStringList labels)
{
    widget->setColumnCount(columnCount);
    widget->setHorizontalHeaderLabels(labels);
    widget->setFont(QFont("Consolas", 12));
    widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    widget->verticalHeader()->setVisible(false);
    widget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    widget->setSelectionMode(QAbstractItemView::NoSelection);
}

static QString regToString(uint32_t value, bool hex)
{
    if (hex)
        return QString("%1").arg(value, 8, 16, QChar('0')).toUpper();

    return QString::number(static_cast<int32_t>(value));
}

static QString emem_prog_err_to_string(emem_prog_err_t err)
{
    if (err == EMEM_PROG_NO_ERROR)
        return "No error";

    QStringList errors;

    if (err & EMEM_PROG_ERR_TEXT_OVERFLOW)
        errors.append("TEXT segment overflow");

    if (err & EMEM_PROG_ERR_DATA_OVERFLOW)
        errors.append("DATA segment overflow");

    if (err & EMEM_PROG_ERR_STACK_SIZE)
        errors.append("Insufficient memory for stack");

    if (err & EMEM_PROG_ERR_NO_TEXT)
        errors.append("Missing TEXT segment");

    if (err & EMEM_PROG_ERR_NO_DATA)
        errors.append("Missing DATA segment");

    return errors.isEmpty() ? QString("Unknown error") : errors.join("\n");
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

    initTableWidget(ui.tableStack, 3, {"Address", "HEX", "Dec"});
    initTableWidget(ui.tableHeap, 3, {"Address", "Size", "Free"});

    QLineEdit* lineEditLocals[32] =
    {
        ui.lblRegL1,  ui.lblRegL2,  ui.lblRegL3,  ui.lblRegL4,
        ui.lblRegL5,  ui.lblRegL6,  ui.lblRegL7,  ui.lblRegL8,
        ui.lblRegL9,  ui.lblRegL10, ui.lblRegL11, ui.lblRegL12,
        ui.lblRegL13, ui.lblRegL14, ui.lblRegL15, ui.lblRegL16,
        ui.lblRegL17, ui.lblRegL18, ui.lblRegL19, ui.lblRegL20,
        ui.lblRegL21, ui.lblRegL22, ui.lblRegL23, ui.lblRegL24,
        ui.lblRegL25, ui.lblRegL26, ui.lblRegL27, ui.lblRegL28,
        ui.lblRegL29, ui.lblRegL30, ui.lblRegL31, ui.lblRegL32
    };

    QLineEdit* lineEditGlobals[32] =
    {
        ui.lblRegG1,  ui.lblRegG2,  ui.lblRegG3,  ui.lblRegG4,
        ui.lblRegG5,  ui.lblRegG6,  ui.lblRegG7,  ui.lblRegG8,
        ui.lblRegG9,  ui.lblRegG10, ui.lblRegG11, ui.lblRegG12,
        ui.lblRegG13, ui.lblRegG14, ui.lblRegG15, ui.lblRegG16,
        ui.lblRegG17, ui.lblRegG18, ui.lblRegG19, ui.lblRegG20,
        ui.lblRegG21, ui.lblRegG22, ui.lblRegG23, ui.lblRegG24,
        ui.lblRegG25, ui.lblRegG26, ui.lblRegG27, ui.lblRegG28,
        ui.lblRegG29, ui.lblRegG30, ui.lblRegG31, ui.lblRegG32
    };

    Emulator* e = new Emulator();
    
    QObject::connect(ui.btnLoadElf, &QCommandLinkButton::clicked, [ui, e](bool)
    {
        emem_elf_hdr_t elf{};

        QString path = QFileDialog::getOpenFileName(
            nullptr,
            "Load EasyMCU executable",
            QString(),
            "EasyMCU Executable (*.eelf);;All files (*)");

        if (path.isEmpty())
            return;

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            QMessageBox::critical(nullptr, "EELF Error", file.errorString());
            return;
        }

        if (file.read(reinterpret_cast<char*>(&elf.elf_size), sizeof(uint32_t)) != sizeof(uint32_t) ||
            file.read(reinterpret_cast<char*>(&elf.data_size), sizeof(uint32_t)) != sizeof(uint32_t) ||
            file.read(reinterpret_cast<char*>(&elf.stack_size), sizeof(uint32_t)) != sizeof(uint32_t))
        {
            QMessageBox::critical(nullptr, "EELF Error", "Invalid EELF header");
            return;
        }

        if (elf.elf_size < elf.data_size || file.size() != static_cast<qint64>(elf.elf_size) + 3 * sizeof(uint32_t))
        {
            QMessageBox::critical(nullptr, "EELF Error", "Invalid EELF size");
            return;
        }

        uint32_t text_size = elf.elf_size - elf.data_size;

        QByteArray text = file.read(text_size);
        QByteArray data = file.read(elf.data_size);

        if (text.size() != text_size || data.size() != elf.data_size)
        {
            QMessageBox::critical(nullptr, "EELF Error", "Cannot read EELF segments");
            return;
        }

        file.close();

        elf.text = reinterpret_cast<uint8_t*>(text.data());
        elf.data = reinterpret_cast<uint8_t*>(data.data());

        emem_prog_err_t error = e->LoadElf(&elf);
        if (error == EMEM_PROG_NO_ERROR)
        {
            ui.memoryLabel->repaint();
            ui.videoLabel->repaint();

            ui.lblProgrammedStatus->setText("PROGRAMMED");
            ui.lblProgrammedStatus->setStyleSheet("background: #000000;\ncolor: #00ff00");
            ui.lblInstruction->setText(e->CpuDisassembleInstruction());
        }
        else
        {
            QMessageBox::critical(nullptr, "EELF Error", emem_prog_err_to_string(error));
        }
    });

    QObject::connect(e, &Emulator::stackPush, [ui](uint32_t address, uint32_t value)
    {
        ui.tableStack->insertRow(0);

        ui.tableStack->setItem(0, 0, new QTableWidgetItem("0x" + QString("%1").arg(address, 8, 16, QChar('0')).toUpper()));
        ui.tableStack->setItem(0, 1, new QTableWidgetItem("0x" + QString("%1").arg(value, 8, 16, QChar('0')).toUpper()));
        ui.tableStack->setItem(0, 2, new QTableWidgetItem(QString::number(value)));
    });

    QObject::connect(e, &Emulator::stackPop, [ui]()
    {
        if (ui.tableStack->rowCount() > 0)
            ui.tableStack->removeRow(0);
    });

    QObject::connect(e, &Emulator::heapUpdate, [ui]()
    {
        ui.tableHeap->setRowCount(0);
    });

    QObject::connect(e, &Emulator::heapUpdateAddress,
        [ui](uint32_t address,
            uint32_t allocatedSize,
            uint32_t available)
    {
        QString hexAddress = "0x" + QString("%1").arg(address, 8, 16, QChar('0')).toUpper();

        int row = ui.tableHeap->rowCount();
        ui.tableHeap->insertRow(row);

        ui.tableHeap->setItem(row, 0, new QTableWidgetItem(hexAddress));
        ui.tableHeap->setItem(row, 1,new QTableWidgetItem(QString::number(allocatedSize)));
        ui.tableHeap->setItem(row, 2, new QTableWidgetItem(QString::number(available)));
    });

    QObject::connect(ui.btnStep, &QCommandLinkButton::clicked, [ui, e, lineEditLocals, lineEditGlobals](bool)
    {
        ecpu_errcode_t err = e->CpuStep();

        ui.memoryLabel->repaint();
        ui.videoLabel->repaint();

        bool hex = ui.checkHexReg->isChecked();

        ui.lblRegPC->setText(regToString(e->CpuPC(), hex));
        ui.lblRegRA->setText(regToString(e->CpuRA(), hex));
        ui.lblRegSP->setText(regToString(e->CpuSP(), hex));
        ui.lblRegError->setText(regToString(e->CpuErr(), hex));

        ui.checkErrZero->setChecked(static_cast<uint32_t>(err) & ERR_ZERO_INSTR);
        ui.checkErrIllegal->setChecked(static_cast<uint32_t>(err) & ERR_ILLG_INSTR);
        ui.checkErrMalformed->setChecked(static_cast<uint32_t>(err) & ERR_MLFM_INSTR);
        ui.checkErrInvalidPtr->setChecked(static_cast<uint32_t>(err) & ERR_UNVALID_PTR);
        ui.checkErrPCOutOfBounds->setChecked(static_cast<uint32_t>(err) & ERR_PC_OOB);
        ui.checkErrRFOutOfBounds->setChecked(static_cast<uint32_t>(err) & ERR_RF_OOB);
        ui.checkErrZeroDiv->setChecked(static_cast<uint32_t>(err) & ERR_ZERO_DIV);
        ui.checkErrOverflow->setChecked(static_cast<uint32_t>(err) & ERR_OVERFLOW);
        ui.checkErrUnderflow->setChecked(static_cast<uint32_t>(err) & ERR_UNDERFLOW);

        uint32_t locals[32];
        uint32_t globals[32];

        e->CpuRegisters(Emulator::CpuRegister::LOCAL, locals);
        e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);

        for (uint8_t i = 0; i < 32; i++)
        {
            setTextIfDifferent(lineEditLocals[i], regToString(locals[i], hex), ui.spinBoxRunDelay->value());
            setTextIfDifferent(lineEditGlobals[i], regToString(globals[i], hex), ui.spinBoxRunDelay->value());
        }

        ui.lblInstruction->setText(e->CpuDisassembleInstruction());
    });

    QTimer* runTimer = new QTimer();
    QTimer* runFast = new QTimer();
    
    runFast->setSingleShot(false);
    runFast->setInterval(0);
    QObject::connect(runFast, &QTimer::timeout, [ui, e]()
    {
        e->CpuStep();
        ui.videoLabel->repaint();
    });

    runTimer->setSingleShot(false);
    QObject::connect(runTimer, &QTimer::timeout, [ui]()
    {
        emit ui.btnStep->clicked();
        //qApp->processEvents();
    });

    QObject::connect(ui.btnRunPause, &QCommandLinkButton::clicked, [ui, runTimer]()
    {
        if (runTimer->isActive())
        {
            runTimer->stop();
            ui.btnRunPause->setText("Run");
            ui.spinBoxRunDelay->setEnabled(true);
        }
        else
        {
            runTimer->setInterval(ui.spinBoxRunDelay->value());
            runTimer->start();

            ui.btnRunPause->setText("Stop");
            ui.spinBoxRunDelay->setEnabled(false);
        }

    });

    QObject::connect(ui.btnRunFast, &QCommandLinkButton::clicked, [ui, runFast]()
    {
        runFast->start();
        ui.videoLabel->repaint();
    });

    QObject::connect(ui.checkHexReg, &QCheckBox::toggled, [=](bool isChecked)
    {
        uint32_t locals[32];
        uint32_t globals[32];

        e->CpuRegisters(Emulator::CpuRegister::LOCAL, locals);
        e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);

        ui.lblRegPC->setText(regToString(e->CpuPC(), isChecked));
        ui.lblRegRA->setText(regToString(e->CpuRA(), isChecked));
        ui.lblRegSP->setText(regToString(e->CpuSP(), isChecked));
        ui.lblRegError->setText(regToString(e->CpuErr(), isChecked));

        for (uint8_t i = 0; i < 32; i++)
        {
            lineEditLocals[i]->setText(regToString(locals[i], isChecked));
            lineEditGlobals[i]->setText(regToString(globals[i], isChecked));
        }
    });

    ui.memoryLabel->AttachEmulator(e);
    ui.videoLabel->AttachEmulator(e);
    window.show();
    return app.exec();
}


