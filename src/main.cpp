#include <QApplication>
#include <QWidget>

#include "ui_emulator.h"






int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

    Emulator* e = new Emulator();
    e->LoadElf();

    ui.memoryLabel->AttachEmulator(e);

    window.show();
    return app.exec();
}


