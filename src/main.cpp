#include <QApplication>
#include <QWidget>

#include "ui_emulator.h"




int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);
    window.show();
    return app.exec();
}


