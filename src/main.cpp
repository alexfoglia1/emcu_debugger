#include <QApplication>
#include <QWidget>
#include <QTimer>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QEvent>
#include <QSignalBlocker>
#include <memory>
#include <chrono>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QKeyEvent>
#include <QClipboard>
#include <QKeySequence>
#include <functional>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
#include <algorithm>
#include <QByteArray>
#include <QResource>
#include <QDebug>
#include <cstring>
#include <iostream>
#include "IEMCUBackend.h"
#include "emulator.h"
#include "EMCU_HW.h"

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

static void setUnknownValueInRegisterLineEdit(QLineEdit* lineEdit)
{
    lineEdit->setStyleSheet("font: 12pt \"Consolas\"; background: #ff0000; color:#ffffff");
}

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
    widget->setWordWrap(false);
    widget->setTextElideMode(Qt::ElideRight);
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

static void cpu_refresh(IEMCUBackend* e, QLineEdit* lineEditLocals[],
    QLineEdit* lineEditGlobals[], const Ui::emulator& ui,
    int blinkDelayMillis, bool blink, uint32_t err, bool showInstruction)
{
    bool hex = ui.checkHexReg->isChecked();

    ui.lblRegPC->setText(regToString(e->CpuPC(), hex));
    ui.lblRegRA->setText(regToString(e->CpuRA(), hex));
    ui.lblRegSP->setText(regToString(e->CpuSP(), hex));
    ui.lblRegFP->setText(regToString(e->CpuFP(), hex));
    ui.lblRegError->setText(regToString(e->CpuErr(), hex));

    ui.checkErrZero->setChecked(static_cast<uint32_t>(err) & ERR_ZERO_INSTR);
    ui.checkErrIllegal->setChecked(static_cast<uint32_t>(err) & ERR_ILLG_INSTR);
    ui.checkErrAluInvalid->setChecked(static_cast<uint32_t>(err) & ERR_ALU_INV_OP);
    ui.checkErrInvalidPtr->setChecked(static_cast<uint32_t>(err) & ERR_UNVALID_PTR);
    ui.checkErrPCOutOfBounds->setChecked(static_cast<uint32_t>(err) & ERR_PC_OOB);
    ui.checkErrRFOutOfBounds->setChecked(static_cast<uint32_t>(err) & ERR_RF_OOB);
    ui.checkErrZeroDiv->setChecked(static_cast<uint32_t>(err) & ERR_ZERO_DIV);
    ui.checkErrOverflow->setChecked(static_cast<uint32_t>(err) & ERR_OVERFLOW);
    ui.checkErrUnderflow->setChecked(static_cast<uint32_t>(err) & ERR_UNDERFLOW);

    uint32_t locals[32];
    uint32_t globals[32];

    e->CpuRegisters(IEMCUBackend::CpuRegister::LOCAL, locals);
    e->CpuRegisters(IEMCUBackend::CpuRegister::GLOBAL, globals);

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

    if (showInstruction)
    {
        ecpu_instr_t* current = e->CurrentInstruction();
        if (current)
            ui.lblInstruction->setText(e->CpuDisassembleInstruction(current, ui.checkHexReg->isChecked()));
        else
            ui.lblInstruction->clear();
    }
    else
        ui.lblInstruction->clear();
}

// The terminal is a byte-stream console, not an editable text document.
class UartTerminalInput : public QObject
{
public:
    UartTerminalInput(QPlainTextEdit* terminal,
        std::function<void(const QByteArray&)> send)
        : QObject(terminal), terminal(terminal), send(send)
    {
        terminal->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched != terminal || event->type() != QEvent::KeyPress)
            return QObject::eventFilter(watched, event);

        auto* key = static_cast<QKeyEvent*>(event);
        if (key->matches(QKeySequence::Paste))
        {
            send(QApplication::clipboard()->text().toLatin1());
            return true;
        }
        if (key->matches(QKeySequence::Copy) && terminal->textCursor().hasSelection())
            return false;
        if (key->matches(QKeySequence::SelectAll))
            return false;

        QByteArray bytes;
        switch (key->key())
        {
        case Qt::Key_Return:
        case Qt::Key_Enter:     bytes = "\r"; break;
        case Qt::Key_Backspace: bytes = "\b"; break;
        case Qt::Key_Tab:       bytes = "\t"; break;
        case Qt::Key_Escape:    bytes = "\x1b"; break;
        default:
            if ((key->modifiers() & Qt::ControlModifier) &&
                !(key->modifiers() & Qt::AltModifier) &&
                key->key() >= Qt::Key_A && key->key() <= Qt::Key_Z)
                bytes.append(static_cast<char>(key->key() - Qt::Key_A + 1));
            else if (!key->text().isEmpty())
                bytes = key->text().toLatin1();
            else
                return false; // Allow navigation/selection in the console.
            break;
        }
        if (!bytes.isEmpty())
            send(bytes);
        return true;
    }

private:
    QPlainTextEdit* terminal;
    std::function<void(const QByteArray&)> send;
};

// Only the emulator needs an RX polling worker. TX now comes from the UI.
class EmulatorUartThreads
{
public:
    ~EmulatorUartThreads() { stop(); }

    void start(Emulator* emulator)
    {
        if (running.exchange(true))
            return;

        rx = std::thread([this, emulator]()
            {
                while (running.load())
                {
                    if (!emulator->PollUart())
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            });
    }

    void stop()
    {
        running.store(false);
        if (rx.joinable()) rx.join();
    }

private:
    std::atomic<bool> running{ false };
    std::thread rx;
};

int main(int argc, char* argv[])
{
    EmulatorApplication app(argc, argv);

    QWidget window;
    Ui::emulator ui;
    ui.setupUi(&window);

    initTableWidget(ui.tableStack, 4, { "Address", "HEX", "Dec", "Symbol"});
    initTableWidget(ui.knownSymbolsTable, 2, { "Symbol", "Address" });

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
    IEMCUBackend* e = &emulator;
    // Keep a partially opened HW instance so a retry never opens the same port twice.
    std::unique_ptr<EMCU_HW> hardware;
    EMCU_HW* hw = nullptr; // Non-null only after BOTH ports have opened.
    bool comOpen = false;
    bool dbgOpen = false;
    bool hwHalted = false; // Requested state, not an acknowledged CPU state.
    EmulatorUartThreads uartThreads;
    auto& mutex = app.emulatorMutex;

    auto appendUart = [&](const QByteArray& bytes)
        {
            // Preserve stream boundaries: no automatic newline per RX chunk.
            QString text = QString::fromLatin1(bytes.constData(), bytes.size());
            text.remove(QChar('\r')); // CRLF -> LF (simple console, no ANSI emulation).
            if (text.isEmpty())
                return;
            QTextCursor cursor = ui.terminalUart->textCursor();
            cursor.movePosition(QTextCursor::End);
            cursor.insertText(text);
            ui.terminalUart->setTextCursor(cursor);
            ui.terminalUart->ensureCursorVisible();
        };

    QObject::connect(&emulator, &IEMCUBackend::uartRx, &window,
        [&](const QByteArray& bytes)
        {
            if (!hw) // Discard any queued RX events after switching to HW.
                appendUart(bytes);
        }, Qt::QueuedConnection);

    UartTerminalInput terminalInput(ui.terminalUart,
        [&](const QByteArray& bytes)
        {
            if (!e->UartWrite(bytes))
                std::cerr << "UART TX failed" << std::endl;
        });

    ui.memoryLabel->AttachBackend(e);
    ui.videoLabel->AttachEmulator(e);
    app.memoryWidget = ui.memoryLabel;
    app.videoWidget = ui.videoLabel;

    std::vector<StackEntry> stackEntries;
    bool stackDirty = true;
    bool vmemDirty = true;
    bool programmed = false;
    uint32_t lastStepError = 0;

    QObject::connect(&emulator, &Emulator::stackPush, &window,
        [&](uint32_t address, uint32_t value)
        {
            stackEntries.push_back({ address, value });
            stackDirty = true;
        }, Qt::DirectConnection);

    QObject::connect(&emulator, &Emulator::stackPop, &window, [&]()
        {
            if (!stackEntries.empty())
                stackEntries.pop_back();
            stackDirty = true;
        }, Qt::DirectConnection);


    QObject::connect(&emulator, &Emulator::vsync, &window, [&]()
        {
            vmemDirty = true;
        }, Qt::DirectConnection);


    enum class RunMode { Paused, Slow, Fast };
    RunMode mode = RunMode::Paused;
    std::atomic<bool> fastRunning{ false };
    std::thread fastThread;

    QTimer slowTimer;
    slowTimer.setTimerType(Qt::PreciseTimer);
    QTimer pendingStepTimer;
    pendingStepTimer.setSingleShot(true);
    QTimer refreshTimer;
    refreshTimer.setInterval(50);

    auto refresh_gui = [&](bool blink = true)
        {
            std::lock_guard<std::recursive_mutex> lock(mutex);
            const int blinkDelay = mode == RunMode::Fast ? 100 : ui.spinBoxRunDelay->value();
            cpu_refresh(e, lineEditLocals, lineEditGlobals, ui, blinkDelay, blink,
                lastStepError, true);

            QMap<uint32_t, int> stackAddresses;
            if (stackDirty)
            {
                ui.tableStack->setUpdatesEnabled(false);
                ui.tableStack->setRowCount(0);
                ui.tableStack->setRowCount(static_cast<int>(stackEntries.size()));
                int row = 0;
                for (auto it = stackEntries.rbegin(); it != stackEntries.rend(); ++it, ++row)
                {
                    QString toolTipText = hw == nullptr ? e->GetSymbol(it->value) : hw->GetSymbol(it->value);
                    QTableWidgetItem* toolTippedItem = new QTableWidgetItem(toolTipText);
                    toolTippedItem->setToolTip(toolTipText);

                    if (stackAddresses.contains(it->address))
                    {
                        ui.tableStack->setItem(stackAddresses[it->address], 0, new QTableWidgetItem("0x" + regToString(it->address, true)));
                        ui.tableStack->setItem(stackAddresses[it->address], 1, new QTableWidgetItem("0x" + regToString(it->value, true)));
                        ui.tableStack->setItem(stackAddresses[it->address], 2, new QTableWidgetItem(QString::number(it->value)));
                        ui.tableStack->setItem(stackAddresses[it->address], 3, toolTippedItem);
                    }
                    else
                    {
                        ui.tableStack->setItem(row, 0, new QTableWidgetItem("0x" + regToString(it->address, true)));
                        ui.tableStack->setItem(row, 1, new QTableWidgetItem("0x" + regToString(it->value, true)));
                        ui.tableStack->setItem(row, 2, new QTableWidgetItem(QString::number(it->value)));
                        ui.tableStack->setItem(row, 3, toolTippedItem);
                        stackAddresses.insert(it->address, row);
                    }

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
            ui.btnSendFile->setEnabled(hw == nullptr);
            ui.btnOpenHw->setEnabled(hw == nullptr);
            ui.lineComPort->setEnabled(!comOpen);
            ui.lineComPortDebug->setEnabled(!dbgOpen);
        };

    auto stopExecution = [&]()
        {
            slowTimer.stop();
            pendingStepTimer.stop();
            if (!hw)
                refreshTimer.stop();
            fastRunning.store(false, std::memory_order_relaxed);
            if (fastThread.joinable())
                fastThread.join();
            mode = RunMode::Paused;
            updateControls();
        };

    auto setHaltChecked = [&](bool checked)
        {
            const QSignalBlocker blocker(ui.checkHalt);
            ui.checkHalt->setChecked(checked);
        };

    auto haltHardware = [&](bool force = false) -> bool
        {
            if (!hw)
                return true;
            if ((force || !hwHalted) && !hw->CpuHalt())
            {
                QMessageBox::warning(&window, "EMCU HW", "Cannot send HALT");
                return false;
            }
            hwHalted = true;
            setHaltChecked(true);
            return true;
        };

    auto stepOnce = [&]()
        {
            // HW serial ports are owned by the GUI thread. Do not call them
            // from the emulator's fast-execution worker.
            {
                std::lock_guard<std::recursive_mutex> lock(mutex);
                lastStepError = static_cast<uint32_t>(e->CpuStep());
            }
            // The HW snapshot arrives asynchronously via readyRead().
            // refreshTimer will display it, also while paused.
            if (!hw)
                refresh_gui();
        };

    QObject::connect(&slowTimer, &QTimer::timeout, &window, [&]()
        {
            if (mode == RunMode::Slow)
                stepOnce();
        });

    QObject::connect(&pendingStepTimer, &QTimer::timeout, &window, [&]()
        {
            if (hw && hwHalted && mode == RunMode::Paused)
                stepOnce();
        });

    QObject::connect(&refreshTimer, &QTimer::timeout, &window, [&]()
        {
            if (hw || mode == RunMode::Fast)
                refresh_gui();
        });

    QObject::connect(ui.btnOpenHw, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            if (hw)
                return;

            const QString com = ui.lineComPort->text().trimmed();
            const QString dbg = ui.lineComPortDebug->text().trimmed();
            if (com.isEmpty() || dbg.isEmpty() || com.compare(dbg, Qt::CaseInsensitive) == 0)
            {
                QMessageBox::warning(&window, "EMCU HW", "Select two different COM ports");
                return;
            }

            if (!hardware)
            {
                hardware.reset(new EMCU_HW());
                QObject::connect(hardware.get(), &IEMCUBackend::uartRx, &window,
                    [&](const QByteArray& bytes)
                    {
                        if (hw)
                            appendUart(bytes);
                    });

                QObject::connect(hardware.get(), &Emulator::stackPush, &window,
                    [&](uint32_t address, uint32_t value)
                    {
                        stackEntries.push_back({ address, value });
                        stackDirty = true;
                    }, Qt::DirectConnection);

                QObject::connect(hardware.get(), &Emulator::stackPop, &window, [&]()
                    {
                        if (!stackEntries.empty())
                            stackEntries.pop_back();
                        stackDirty = true;
                    }, Qt::DirectConnection);

                QObject::connect(hardware.get(), &EMCU_HW::breakpointHit, &window, [&]()
                    {
                        stopExecution();

                        auto* table = ui.knownSymbolsTable;
                        table->clearSelection();

                        for (int row = 0; row < table->rowCount(); row++)
                        {
                            const uint32_t itemAddr = table->item(row, 1)->data(Qt::UserRole).toUInt();

                            if (itemAddr == e->CpuPC())
                            {
                                for (int col = 0; col < table->columnCount(); col++)
                                {
                                    if (auto* item = table->item(row, col))
                                    {
                                        item->setBackground(QColor(40, 180, 40));
                                        item->setForeground(Qt::white);
                                    }
                                }

                                table->scrollToItem(table->item(row, 0), QAbstractItemView::PositionAtCenter);
                                break;
                            }
                        }
                    });
            }

            if (!comOpen)
                comOpen = hardware->OpenComPort(com);
            if (comOpen && !dbgOpen)
                dbgOpen = hardware->OpenDbgPort(dbg);

            if (!comOpen || !dbgOpen)
            {
                updateControls();
                QMessageBox::critical(&window, "EMCU HW",
                    QString("Cannot open %1. Emulator remains active.")
                    .arg(!comOpen ? com : dbg));
                return;
            }

            // Only switch after both ports are successfully opened.
            stopExecution();
            uartThreads.stop(); // join software UART RX before switching
            hw = hardware.get();
            e = hw;
            ui.memoryLabel->ClearElfs();
            ui.terminalUart->clear();
            QObject::disconnect(&emulator, nullptr, &window, nullptr);
            ui.memoryLabel->AttachBackend(e);
            ui.videoLabel->AttachEmulator(e);
            stackEntries.clear();
            stackDirty = true;
            vmemDirty = true;
            programmed = false;
            lastStepError = 0;
            ui.lblProgrammedStatus->setText("NOT PROGRAMMED");
            ui.lblProgrammedStatus->setStyleSheet("background: #000000; color: #ffff00");
            window.setWindowTitle("EMCU Debugger - Hardware");
            ui.btnOpenHw->setText("HW Open");

            for (auto* lineEdit : lineEditGlobals)
            {
                setUnknownValueInRegisterLineEdit(lineEdit);
            }
            for (auto* lineEdit : lineEditLocals)
            {
                setUnknownValueInRegisterLineEdit(lineEdit);
            }

            if (ui.checkHalt->isChecked())
                haltHardware();

            refreshTimer.start();
            refresh_gui(false);
            updateControls();
        });

    QObject::connect(ui.checkHalt, &QCheckBox::toggled, &window, [&](bool checked)
        {
            // Before Open HW this checkbox is just a connection preference.
            // Unchecking does not resume the CPU: Run Fast explicitly does that.
            if (hw && checked)
            {
                stopExecution();
                haltHardware(true);
            }
        });

    QObject::connect(ui.checkRst, &QCheckBox::toggled, &window, [&](bool checked)
        {
            if (hw && checked)
            {
                hw->Reset();
                ui.checkRst->setChecked(false);
            }
        });

    QObject::connect(ui.btnStep, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            stopExecution();
            if (hw && !hwHalted)
            {
                // Allow the asynchronous HALT/dump exchange to settle before STEP.
                // This is a fixed guard, not a protocol acknowledgment.
                if (haltHardware())
                    pendingStepTimer.start(10);
                return;
            }
            stepOnce();
        });

    QObject::connect(ui.btnRunPause, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            const bool wasSlow = mode == RunMode::Slow;
            stopExecution();
            if (!wasSlow)
            {
                if (hw && !haltHardware())
                    return;
                mode = RunMode::Slow;
                slowTimer.start((std::max)(1, ui.spinBoxRunDelay->value()));
                updateControls();
            }
            else
                refresh_gui();
        });

    QObject::connect(ui.btnRunFast, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            const bool wasFast = mode == RunMode::Fast;
            stopExecution();
            if (hw)
            {
                if (wasFast)
                {
                    haltHardware();
                    return;
                }
                // One single CONTINUE command. No fast worker, no STEP polling.
                if (!hw->CpuContinue())
                {
                    QMessageBox::warning(&window, "EMCU HW", "Cannot send CONTINUE");
                    return;
                }
                hwHalted = false;
                setHaltChecked(false);
                mode = RunMode::Fast;
                updateControls();
                return;
            }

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
                                lastStepError = static_cast<uint32_t>(emulator.CpuStep());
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
    std::unique_ptr<emem_elf_hdr_t> loadedElf;
    QByteArray loadedText;
    QByteArray loadedData;

    QObject::connect(ui.btnLoadElf, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            // A running hardware bootloader must remain running during UART loading.
            if (!hw || mode != RunMode::Fast)
                stopExecution();
            refresh_gui(false);


            QString path = QFileDialog::getOpenFileName(
                &window,
                "Load EMCU executable",
                QString(),
                "EMCU Executable (*.eelf);;All files (*)");

            if (path.isEmpty())
                return;

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                QMessageBox::critical(&window, "EELF Error", file.errorString());
                return;
            }

            std::unique_ptr<emem_elf_hdr_t> candidateElf(new emem_elf_hdr_t{});
            emem_elf_hdr_t* elf = candidateElf.get();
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


                loadedText.swap(text);
                loadedData.swap(data);
                loadedElf.swap(candidateElf);
                ui.memoryLabel->AddElf(loadedElf.get(), path);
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
                "EMCU Executable (*.eelf);;All files (*)");

            if (path.isEmpty())
                return;

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                QMessageBox::critical(&window, "EELF Error", file.errorString());
                return;
            }
            
            const QByteArray content = file.readAll();

            emem_elf_hdr_t elf{};
            bool isElf = false;

            if (content.size() >= sizeof(elf))
            {
                std::memcpy(&elf, content.constData(), 16);

                isElf =
                    elf.elf_size == content.size() - 16 &&
                    elf.data_size <= elf.elf_size &&
                    (elf.elf_size - elf.data_size) >= sizeof(ecpu_instr_t) &&
                    (elf.elf_size - elf.data_size) % sizeof(ecpu_instr_t) == 0;
            }

            e->UartWrite(content);

            if (isElf)
            {
                ui.memoryLabel->AddElf(&elf, path);

                ui.lblProgrammedStatus->setText("PROGRAMMED");
                ui.lblProgrammedStatus->setStyleSheet(
                    "background: #000000;\ncolor: #00ff00"
                );
            }

            file.close();
        });

    QObject::connect(ui.btnLoadSymbolFile, &QCommandLinkButton::clicked, &window, [&](bool)
        {
            QString path = QFileDialog::getOpenFileName(
                &window,
                "File",
                QString(),
                "EMCU Memory Map (*.map);;All files (*)");

            if (path.isEmpty())
                return;

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                QMessageBox::critical(&window, "Symbol File Error", file.errorString());
                return;
            }

            const QByteArray content = file.readAll();
            auto* table = ui.knownSymbolsTable;

            const bool sortingEnabled = table->isSortingEnabled();
            table->setSortingEnabled(false);

            for (const QByteArray& line : content.split('\n'))
            {
                const auto fields = line.simplified().split(' ');

                if (fields.size() != 4 || (fields[0] != ".text" && fields[0] != ".data"))
                    continue;

                bool ok;
                const uint32_t address = fields[1].toUInt(&ok, 16);

                if (!ok)
                    continue;

                const QString symbol = QString::fromUtf8(fields[3]);
                e->RegisterSymbol(address, symbol);

                if (hw)
                    hw->RegisterSymbol(address, symbol);

                if (fields[0] == ".text")
                {
                    const int row = table->rowCount();
                    table->insertRow(row);

                    auto* symbolItem = new QTableWidgetItem(symbol);
                    auto* addressItem = new QTableWidgetItem(QString("0x%1").arg(address, 8, 16, QChar('0')).toUpper());
                    symbolItem->setToolTip(symbol);

                    addressItem->setData(Qt::UserRole, address);

                    table->setItem(row, 0, symbolItem);
                    table->setItem(row, 1, addressItem);
                }
            }

            table->setSortingEnabled(sortingEnabled);
            file.close();
        });

    QSet<uint32_t> breakpoints;
    QObject::connect(ui.knownSymbolsTable, &QTableWidget::cellDoubleClicked, &window, [&](int row, int)
        {
            const uint32_t address = ui.knownSymbolsTable->item(row, 1)->data(Qt::UserRole).toUInt();
            const bool enabled = !breakpoints.contains(address);

            if (enabled)
                breakpoints.insert(address);
            else
                breakpoints.remove(address);

            for (int col = 0; col < ui.knownSymbolsTable->columnCount(); col++)
            {
                if (auto* item = ui.knownSymbolsTable->item(row, col))
                {
                    item->setBackground(enabled ? QBrush(QColor(180, 40, 40)) : QBrush());
                    item->setForeground(enabled ? QBrush(Qt::white) : QBrush());
                }
            }

            if (hw)
            {
                for (int _row = 0; _row < ui.knownSymbolsTable->rowCount(); _row++)
                {
                    if (row == _row) continue;

                    for (int col = 0; col < ui.knownSymbolsTable->columnCount(); col++)
                    {
                        auto* item = ui.knownSymbolsTable->item(_row, col);
                        item->setBackground(QBrush());
                        item->setForeground(QBrush());
                    }
                }
                breakpoints.clear();
                breakpoints.insert(address);
            }
            e->ToggleBreakpoint(address);
        });

    QObject::connect(e, &Emulator::breakpointHit, &window, [&]()
        {
            stopExecution();

            auto* table = ui.knownSymbolsTable;
            table->clearSelection();

            for (int row = 0; row < table->rowCount(); row++)
            {
                const uint32_t itemAddr = table->item(row, 1)->data(Qt::UserRole).toUInt();

                if (itemAddr == e->CpuPC())
                {
                    for (int col = 0; col < table->columnCount(); col++)
                    {
                        if (auto* item = table->item(row, col))
                        {
                            item->setBackground(QColor(40, 180, 40));
                            item->setForeground(Qt::white);
                        }
                    }

                    table->scrollToItem(table->item(row, 0), QAbstractItemView::PositionAtCenter);
                    break;
                }
            }
        });


    refresh_gui(false);
    updateControls();

    if (!hw)
        uartThreads.start(&emulator);

    window.show();
    const int result = app.exec();

    stopExecution();
    refreshTimer.stop();
    uartThreads.stop();
    QObject::disconnect(e, nullptr, &window, nullptr);
    ui.memoryLabel->AttachBackend(nullptr);
    ui.videoLabel->AttachEmulator(nullptr);
    app.memoryWidget = nullptr;
    app.videoWidget = nullptr;
    return result;
}
