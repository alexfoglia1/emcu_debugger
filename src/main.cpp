#include <QApplication>
#include <QWidget>
#include <QTimer>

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


int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

    ui.tableStack->setColumnCount(3);
    ui.tableStack->setHorizontalHeaderLabels(
        { "Address", "HEX", "DEC" });

    ui.tableStack->setFont(QFont("Consolas", 12));

    ui.tableStack->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    ui.tableStack->verticalHeader()->setVisible(false);

    ui.tableStack->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);

    ui.tableStack->setSelectionMode(
        QAbstractItemView::NoSelection);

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
        e->LoadElf();
        ui.memoryLabel->repaint();
        ui.lblProgrammedStatus->setText("PROGRAMMED");
        ui.lblProgrammedStatus->setStyleSheet("background: #000000;\ncolor: #00ff00");
        ui.lblInstruction->setText(e->CpuDisassembleInstruction());
    });

    QObject::connect(e, &Emulator::stackPush, [ui](uint32_t data_address, uint32_t value)
    {
        ui.tableStack->insertRow(0);
        /** Current address of stack pointer */
        ui.tableStack->setItem(0, 0, new QTableWidgetItem("0x" + QString("%1").arg(data_address, 8, 16, QChar('0')).toUpper()));

        ui.tableStack->setItem(0, 1, new QTableWidgetItem("0x" + QString("%1").arg(value, 8, 16, QChar('0')).toUpper()));
        ui.tableStack->setItem(0, 2, new QTableWidgetItem(QString::number(value)));
    });

    QObject::connect(e, &Emulator::stackPop, [ui]()
    {
        if (ui.tableStack->rowCount() > 0)
            ui.tableStack->removeRow(0);
    });

    QObject::connect(ui.btnStep, &QCommandLinkButton::clicked, [ui, e, lineEditLocals, lineEditGlobals](bool)
    {
        ecpu_errcode_t err = e->CpuStep();

        ui.memoryLabel->repaint();
        ui.videoLabel->repaint();

        ui.lblRegPC->setText(QString::number(e->CpuPC(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegRA->setText(QString::number(e->CpuRA(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegSP->setText(QString::number(e->CpuSP(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegError->setText(QString::number(e->CpuErr(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());

        uint32_t locals[32];
        uint32_t globals[32];

        e->CpuRegisters(Emulator::CpuRegister::LOCAL,  locals);
        e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);


        for (uint8_t i = 0; i < 32; i++)
        {
            setTextIfDifferent(lineEditLocals[i], QString::number(locals[i], ui.checkHexReg->isChecked() ? 16 : 10).toUpper(), ui.spinBoxRunDelay->value());
            setTextIfDifferent(lineEditGlobals[i], QString::number(globals[i, ui.checkHexReg->isChecked() ? 16 : 10]).toUpper(), ui.spinBoxRunDelay->value());
        }

        ui.lblInstruction->setText(e->CpuDisassembleInstruction());
    });

    QTimer* runTimer = new QTimer();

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

    QObject::connect(ui.checkHexReg, &QCheckBox::stateChanged, [ui, e, lineEditLocals, lineEditGlobals](int isChecked)
    {
        uint32_t locals[32];
        uint32_t globals[32];

        e->CpuRegisters(Emulator::CpuRegister::LOCAL, locals);
        e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);

        ui.lblRegPC->setText(QString::number(e->CpuPC(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegRA->setText(QString::number(e->CpuRA(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegSP->setText(QString::number(e->CpuSP(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());
        ui.lblRegError->setText(QString::number(e->CpuErr(), ui.checkHexReg->isChecked() ? 16 : 10).toUpper());

        for (uint8_t i = 0; i < 32; i++)
        {
            lineEditLocals[i]->setText(QString::number(locals[i],  isChecked ? 16 : 10).toUpper());
            lineEditLocals[i]->setText(QString::number(globals[i], isChecked ? 16 : 10).toUpper());
        }
    });

    ui.memoryLabel->AttachEmulator(e);
    ui.videoLabel->AttachEmulator(e);
    window.show();
    return app.exec();
}


