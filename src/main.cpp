#include <QApplication>
#include <QWidget>

#include "ui_emulator.h"






int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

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

    QObject::connect(ui.btnStep, &QCommandLinkButton::clicked, [ui, e, lineEditLocals, lineEditGlobals](bool)
    {
        ecpu_errcode_t err = e->CpuStep();

        ui.memoryLabel->repaint();

        ui.lblRegPC->setText(QString::number(e->CpuPC()));
        ui.lblRegRA->setText(QString::number(e->CpuRA()));
        ui.lblRegSP->setText(QString::number(e->CpuSP()));
        ui.lblRegError->setText(QString::number(e->CpuErr()));

        uint32_t locals[32];
        uint32_t globals[32];

        e->CpuRegisters(Emulator::CpuRegister::LOCAL,  locals);
        e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);

        for (uint8_t i = 0; i < 32; i++)
        {
            lineEditLocals[i]->setText(QString::number(locals[i]));
            lineEditGlobals[i]->setText(QString::number(globals[i]));
        }

        ui.lblInstruction->setText(e->CpuDisassembleInstruction());

    });

    ui.memoryLabel->AttachEmulator(e);

    window.show();
    return app.exec();
}


