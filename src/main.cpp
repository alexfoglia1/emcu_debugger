#include <QApplication>
#include <QWidget>
#include <QTimer>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QEvent>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
#include <algorithm>
#include <QByteArray>
#include <QResource>
#include <iostream>

#include "ui_emulator.h"

class EmulatorApplication : public QApplication
{
public:
    using QApplication::QApplication;

    std::recursive_mutex emulatorMutex;
    QObject* memoryWidget = nullptr;
    QObject* videoWidget = nullptr;

    bool notify(QObject* receiver, QEvent* event) override
    {
        if (event->type() == QEvent::Paint &&
            (receiver == memoryWidget || receiver == videoWidget))
        {
            std::lock_guard<std::recursive_mutex> lock(emulatorMutex);
            return QApplication::notify(receiver, event);
        }
        return QApplication::notify(receiver, event);
    }
};

struct StackEntry
{
    uint32_t address;
    uint32_t value;
};

static void setTextIfDifferent(QLineEdit* lineEdit, QString newText, int blinkDelayMillis)
{
    QString currentText = lineEdit->text();

    if (currentText.compare(newText) != 0)
    {
        lineEdit->setText(newText);
        lineEdit->setStyleSheet("font: 12pt \"Consolas\"; background: #00ff00");

        QTimer* timer = lineEdit->findChild<QTimer*>("registerBlinkTimer", Qt::FindDirectChildrenOnly);
        if (!timer)
        {
            timer = new QTimer(lineEdit);
            timer->setObjectName("registerBlinkTimer");
            timer->setSingleShot(true);
            QObject::connect(timer, &QTimer::timeout, lineEdit, [lineEdit]()
            {
                lineEdit->setStyleSheet("font: 12pt \"Consolas\"");
            });
        }
        timer->start((std::max)(1, blinkDelayMillis));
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

    if (err & EMEM_PROG_ERR_ELF_SIZE)
        errors.append("Invalid elf size");

    if (err & EMEM_PROG_ERR_NO_TEXT)
        errors.append("Missing TEXT segment");

    if (err & EMEM_PROG_ERR_NO_DATA)
        errors.append("Missing DATA segment");

    return errors.isEmpty() ? QString("Unknown error") : errors.join("\n");
}

static void emulator_cpu_refresh(Emulator* e, QLineEdit* lineEditLocals[],
    QLineEdit* lineEditGlobals[], const Ui::emulator& ui,
    int blinkDelayMillis, bool blink, uint32_t err, bool programmed)
{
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

    ui.lblVmemFlags->setText(regToString(static_cast<uint32_t>(e->MemoryVmemFlags()), hex));

    uint32_t locals[32];
    uint32_t globals[32];

    e->CpuRegisters(Emulator::CpuRegister::LOCAL, locals);
    e->CpuRegisters(Emulator::CpuRegister::GLOBAL, globals);

    for (uint8_t i = 0; i < 32; i++)
    {
        if (blink)
        {
            setTextIfDifferent(lineEditLocals[i], regToString(locals[i], hex), blinkDelayMillis);
            setTextIfDifferent(lineEditGlobals[i], regToString(globals[i], hex), blinkDelayMillis);
        }
        else
        {
            lineEditLocals[i]->setText(regToString(locals[i], hex));
            lineEditGlobals[i]->setText(regToString(globals[i], hex));
        }
    }

    if (programmed) 
        ui.lblInstruction->setText(e->CpuDisassembleInstruction());
}

static void startUartRxThread()
{
    std::thread* uart_rx = new std::thread([&]()
        {
            std::cout << "Started UART RX Thread from EasyMCU" << std::endl;
            bool readDone = false;
            while (true)
            {
                uint8_t byte_rx = EasyMCU_TransmitSerialByte(&readDone);
                if (readDone)
                {
                    std::cout << byte_rx;
                }
                std::this_thread::yield();
            }
        });
}

#include <conio.h>
#include <thread>
#include <chrono>

static void startUartTxThread()
{
    std::thread([]()
        {
            std::cout << "Started UART TX Thread to EMCU" << std::endl;

            while (true)
            {
                if (_kbhit())
                {
                    int ch = _getch();

                    EasyMCU_ReceiveSerialByte(
                        static_cast<uint8_t>(ch)
                    );
                }
                else
                {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(1)
                    );
                }
            }
        }).detach();
}

int main(int argc, char* argv[])
{
    EmulatorApplication app(argc, argv);

    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

    initTableWidget(ui.tableStack, 3, { "Address", "HEX", "Dec" });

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

    Emulator emulator;
    Emulator* e = &emulator;
    auto& mutex = app.emulatorMutex;

    ui.memoryLabel->AttachEmulator(e);
    ui.videoLabel->AttachEmulator(e);
    app.memoryWidget = ui.memoryLabel;
    app.videoWidget = ui.videoLabel;

    std::vector<StackEntry> stackEntries;
    bool stackDirty = true;
    bool vmemDirty = true;
    bool programmed = false;
    uint32_t lastStepError = 0;

    QObject::connect(e, &Emulator::stackPush, &window,
        [&](uint32_t address, uint32_t value)
        {
            stackEntries.push_back({ address, value });
            stackDirty = true;
        }, Qt::DirectConnection);

    QObject::connect(e, &Emulator::stackPop, &window, [&]()
        {
            if (!stackEntries.empty())
                stackEntries.pop_back();
            stackDirty = true;
        }, Qt::DirectConnection);


    QObject::connect(e, &Emulator::vsync, &window, [&]()
        {
            vmemDirty = true;
        }, Qt::DirectConnection);


    enum class RunMode { Paused, Slow, Fast };
    RunMode mode = RunMode::Paused;
    std::atomic<bool> fastRunning{ false };
    std::thread fastThread;

    QTimer slowTimer;
    slowTimer.setTimerType(Qt::PreciseTimer);
    QTimer refreshTimer;
    refreshTimer.setInterval(50);

    auto refresh_gui = [&](bool blink = true)
        {
            std::lock_guard<std::recursive_mutex> lock(mutex);
            const int blinkDelay = mode == RunMode::Fast ? 100 : ui.spinBoxRunDelay->value();
            emulator_cpu_refresh(e, lineEditLocals, lineEditGlobals, ui, blinkDelay, blink, lastStepError, programmed);

            if (stackDirty)
            {
                ui.tableStack->setUpdatesEnabled(false);
                ui.tableStack->setRowCount(0);
                ui.tableStack->setRowCount(static_cast<int>(stackEntries.size()));
                int row = 0;
                for (auto it = stackEntries.rbegin(); it != stackEntries.rend(); ++it, ++row)
                {
                    ui.tableStack->setItem(row, 0, new QTableWidgetItem("0x" + regToString(it->address, true)));
                    ui.tableStack->setItem(row, 1, new QTableWidgetItem("0x" + regToString(it->value, true)));
                    ui.tableStack->setItem(row, 2, new QTableWidgetItem(QString::number(it->value)));
                }
                ui.tableStack->setUpdatesEnabled(true);
                stackDirty = false;
            }

            if (vmemDirty)
            {
                ui.videoLabel->update();
                vmemDirty = false;
            }
        };

    auto updateControls = [&]()
        {
            ui.btnRunPause->setText(mode == RunMode::Slow ? "Stop" : "Run");
            ui.btnRunFast->setText(mode == RunMode::Fast ? "Stop Fast" : "Run Fast");
            ui.spinBoxRunDelay->setEnabled(mode != RunMode::Slow);
        };

    auto stopExecution = [&]()
        {
            slowTimer.stop();
            refreshTimer.stop();
            fastRunning.store(false, std::memory_order_relaxed);
            if (fastThread.joinable())
                fastThread.join();
            mode = RunMode::Paused;
            updateControls();
        };

    auto stepOnce = [&]()
        {
            {
                std::lock_guard<std::recursive_mutex> lock(mutex);
                lastStepError = static_cast<uint32_t>(e->CpuStep());
            }
            refresh_gui();
        };

    QObject::connect(&slowTimer, &QTimer::timeout, &window, [&]()
        {
            if (mode == RunMode::Slow)
                stepOnce();
        });

    QObject::connect(&refreshTimer, &QTimer::timeout, &window, [&]()
        {
            if (mode == RunMode::Fast)
                refresh_gui();
        });

    QObject::connect(ui.btnStep, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            stopExecution();
            stepOnce();
        });

    QObject::connect(ui.btnRunPause, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            const bool wasSlow = mode == RunMode::Slow;
            stopExecution();
            if (!wasSlow)
            {
                mode = RunMode::Slow;
                slowTimer.start((std::max)(1, ui.spinBoxRunDelay->value()));
                updateControls();
            }
            else
            {
                refresh_gui();
            }
        });

    QObject::connect(ui.btnRunFast, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            const bool wasFast = mode == RunMode::Fast;
            stopExecution();
            if (wasFast)
            {
                refresh_gui();
                return;
            }

            mode = RunMode::Fast;
            fastRunning.store(true, std::memory_order_relaxed);
            fastThread = std::thread([&]()
                {
                    constexpr int batchSize = 1024;
                    while (fastRunning.load(std::memory_order_relaxed))
                    {
                        {
                            std::lock_guard<std::recursive_mutex> lock(mutex);
                            for (int i = 0; i < batchSize; ++i)
                            {
                                if (!fastRunning.load(std::memory_order_relaxed))
                                    break;
                                lastStepError = static_cast<uint32_t>(e->CpuStep());
                            }
                        }
                        std::this_thread::yield();
                    }
                });
            refreshTimer.start();
            updateControls();
        });

    QObject::connect(ui.checkHexReg, &QCheckBox::toggled, &window, [&](bool)
        {
            refresh_gui(false);
        });
    emem_elf_hdr_t* elf = new emem_elf_hdr_t();

    QObject::connect(ui.btnLoadElf, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            stopExecution();
            refresh_gui(false);
            

            QString path = QFileDialog::getOpenFileName(
                &window,
                "Load EasyMCU executable",
                QString(),
                "EasyMCU Executable (*.eelf);;All files (*)");

            if (path.isEmpty())
                return;

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                QMessageBox::critical(&window, "EELF Error", file.errorString());
                return;
            }

            if (file.read(reinterpret_cast<char*>(&elf->elf_size), sizeof(uint32_t)) != sizeof(uint32_t) ||
                file.read(reinterpret_cast<char*>(&elf->data_size), sizeof(uint32_t)) != sizeof(uint32_t) ||
                file.read(reinterpret_cast<char*>(&elf->text_base), sizeof(uint32_t)) != sizeof(uint32_t) ||
                file.read(reinterpret_cast<char*>(&elf->data_base), sizeof(uint32_t)) != sizeof(uint32_t))
            {
                QMessageBox::critical(&window, "EELF Error", "Invalid EELF header");
                return;
            }

            if (elf->elf_size < elf->data_size || file.size() != static_cast<qint64>(elf->elf_size) + 4 * sizeof(uint32_t))
            {
                QMessageBox::critical(&window, "EELF Error", "Invalid EELF size");
                return;
            }

            uint32_t text_size = elf->elf_size - elf->data_size;

            QByteArray text = file.read(text_size);
            QByteArray data = file.read(elf->data_size);

            if (text.size() != text_size || data.size() != elf->data_size)
            {
                QMessageBox::critical(&window, "EELF Error", "Cannot read EELF segments");
                return;
            }

            file.close();

            elf->text = reinterpret_cast<uint8_t*>(text.data());
            elf->data = reinterpret_cast<uint8_t*>(data.data());

            emem_prog_err_t error = e->LoadElf(elf);
            if (error == EMEM_PROG_NO_ERROR)
            {
                programmed = true;
                lastStepError = static_cast<uint32_t>(e->CpuErr());
                stackEntries.clear();
                stackDirty = true;
                refresh_gui(false);


                ui.memoryLabel->AttachElf(elf);
                ui.lblProgrammedStatus->setText("PROGRAMMED");
                ui.lblProgrammedStatus->setStyleSheet("background: #000000;\ncolor: #00ff00");
            }
            else
            {
                refresh_gui(false);
                QMessageBox::critical(&window, "EELF Error", emem_prog_err_to_string(error));
            }
        });
    QObject::connect(ui.btnSendFile, &QCommandLinkButton::clicked, &window, [&](bool)
        {

            QString path = QFileDialog::getOpenFileName(
                &window,
                "File",
                QString(),
                "EasyMCU Executable (*.eelf);;All files (*)");

            if (path.isEmpty())
                return;

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                QMessageBox::critical(&window, "EELF Error", file.errorString());
                return;
            }

            char read;
            while (!file.atEnd())
            {
                file.read(&read, 1);
                EasyMCU_ReceiveSerialByte(read);
                std::cout << ".";
            }

            file.close();

            std::cout << "Done\n";
        });

    refresh_gui(false);
    updateControls();

    startUartRxThread();
    startUartTxThread();

    window.show();
    const int result = app.exec();

    stopExecution();
    QObject::disconnect(e, nullptr, &window, nullptr);
    ui.memoryLabel->AttachEmulator(nullptr);
    ui.videoLabel->AttachEmulator(nullptr);
    app.memoryWidget = nullptr;
    app.videoWidget = nullptr;
    return result;
}
