// EMCU_HW.cpp

#include "EMCU_HW.h"

#include <stdlib.h>
#include <QtCore/QtEndian>
#include <QFile>
#include <cstring>

EMCU_HW::EMCU_HW()
{
	_hardwareSymbols =
	{
		{RAM_BASE,		 "RAM_BASE"},
		{SDRAM_BASE,	 "SDRAM_BASE"},
		{RAM_MAX,		 "RAM_MAX"},
		{SDRAM_MAX,		 "SDRAM_MAX"},
		{PALETTE_BASE,	 "PALETTE_BASE"},
		{VMEM_BASE,		 "VMEM_BASE"},
		{PALETTE_MAX,	 "PALETTE_MAX"},
		{VMEM_MAX,		 "VMEM_MAX"},
		{UART_BASE,		 "UART_IO"},
		{UART_BASE + 1,  "UART_RXLEN"},
		{UART_BASE + 2,  "UART_TXLEN"},
		{TICKS_BASE,	 "TICKS[7:0]"},
		{TICKS_BASE + 1, "TICKS[15:8]"},
		{TICKS_BASE + 2, "TICKS[23:16]"},
		{TICKS_BASE + 3, "TICKS[31:24]"},
		{PSPAD_BASE,	 "PSPAD[7:0]"},
		{PSPAD_BASE + 1, "PSPAD[15:8]"},
		{VBLANK_BASE,	 "VBLANK"},
		{TONE_BASE,		 "TONE[7:0]"},
		{TONE_BASE + 1,	 "TONE[15:8]"},
	};

	_softwareSymbols =
	{
		{MEM_ADDR_BOOTLOADER_END,	"BOOTLOADER_MAX"},
		{MEM_ADDR_IVT_BASE,			"IVT_BASE"},
		{MEM_ADDR_IVT_END,			"IVT_MAX"},
		{0x00000FA0u,				"BOOT_ELF_MEM_DEST_ADDR"},
		{0x00000FAFu,				"BOOT_ELF_HEADER_MAX"},
		{0x00000FF0u,				"BOOT_PRINT_BUFFER_ADDR"},
		{MEM_ADDR_APP_BASE,			"APP_BASE_ADDR"},
	};

	_comPort = nullptr;
	_comPortDbg = nullptr;
	_expectedBreakpointAddress = 0xffffffff;
	_reachedBreakpointAddress =  0xffffffff;

	_lastSnapshot = { 0 };
	memset(&_lastRegisters, 0x00, sizeof(uint32_t) * 64);

	_rxState = emcu_debug_rx_state_t::IDLE;
	_rxBytes = 0;
}

uint32_t EMCU_HW::MemoryRamSize()
{
	return RAM_SIZE;
}

uint32_t EMCU_HW::MemorySDRamSize()
{
	return SDRAM_SIZE;
}

uint32_t EMCU_HW::MemoryVMemSize()
{
	return VMEM_SIZE;
}

uint32_t EMCU_HW::MemoryStackSize()
{
	return 0; // Not yet implemented verilog
}

uint32_t EMCU_HW::MemoryPaletteSize()
{
	return PALETTE_SIZE;
}

uint32_t EMCU_HW::MemoryTotalSize()
{
	return TOTAL_MEMORY_SIZE;
}

uint32_t EMCU_HW::MemoryRamBase()
{
	return RAM_BASE;
}

uint32_t EMCU_HW::MemorySDRamBase()
{
	return SDRAM_BASE;
}

uint32_t EMCU_HW::MemoryVMemBase()
{
	return VMEM_BASE;
}

uint32_t EMCU_HW::MemoryStackBase()
{
	return _lastSnapshot.fp;
}

uint32_t EMCU_HW::MemoryPaletteBase()
{
	return PALETTE_BASE;
}

const uint8_t* EMCU_HW::MemoryGetVMemPtr()
{
	return 0; // Not yet implemented verilog ( never will )
}

const uint8_t* EMCU_HW::MemoryGetPalettePtr()
{
	return NULL; // Not yet implemented verilog ( never will )
}

emem_prog_err_t EMCU_HW::LoadElf(emem_elf_hdr_t* elf)
{
	if (_comPortDbg)
	{
		_comPortDbg->write("r", 1);
		_comPortDbg->flush();
	}

	if (_comPort)
	{
		qint64 len = 0;
		len += _comPort->write(reinterpret_cast<const char*>(elf), 16);
		len += _comPort->write(reinterpret_cast<const char*>(elf->text), elf->elf_size - elf->data_size);
		len += _comPort->write(reinterpret_cast<const char*>(elf->data), elf->data_size);

		return (len == (static_cast<qint64>(16) + static_cast<qint64>(elf->elf_size))) ? EMEM_PROG_NO_ERROR : EMEM_PROG_ERR_ELF_SIZE;
	}

	return static_cast<emem_prog_err_t>((EMEM_PROG_ERR_NO_TEXT | EMEM_PROG_ERR_NO_DATA));
}

uint32_t EMCU_HW::CpuPC()
{
	return _lastSnapshot.program_counter;
}

uint32_t EMCU_HW::CpuRA()
{
	return _lastSnapshot.ra;
}

uint32_t EMCU_HW::CpuFP()
{
	return _lastSnapshot.fp;
}

uint32_t EMCU_HW::CpuSP()
{
	return _lastSnapshot.sp;
}

uint32_t EMCU_HW::CpuErr()
{
	return _lastSnapshot.regerr;
}

void EMCU_HW::CpuRegisters(IEMCUBackend::CpuRegister type, uint32_t registers[32])
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	uint32_t base = (type == IEMCUBackend::CpuRegister::GLOBAL) ? 32 : 0;
	for (uint8_t i = 0; i < 32; i++)
	{
		registers[i] = _lastRegisters[base + i];
	}
}

ecpu_instr_t* EMCU_HW::CurrentInstruction()
{
	ecpu_instr_t* current = reinterpret_cast<ecpu_instr_t*>(&_lastSnapshot.opcode);

	return current;
}

ecpu_errcode_t EMCU_HW::CpuStep()
{
	ecpu_errcode_t assert_all = static_cast<ecpu_errcode_t>(ecpu_errcode_t::ERR_ILLG_INSTR  |
															ecpu_errcode_t::ERR_ALU_INV_OP  |
															ecpu_errcode_t::ERR_OVERFLOW    |
															ecpu_errcode_t::ERR_PC_OOB      |
															ecpu_errcode_t::ERR_RF_OOB      |
															ecpu_errcode_t::ERR_UNDERFLOW   |
															ecpu_errcode_t::ERR_UNVALID_PTR |
															ecpu_errcode_t::ERR_ZERO_DIV    |
															ecpu_errcode_t::ERR_ZERO_INSTR);
	if (_comPortDbg)
	{
		_comPortDbg->write("s", 1);
		_comPortDbg->flush();
		_comPortDbg->write("p", 1);
		_comPortDbg->flush();

		return static_cast<ecpu_errcode_t>(_lastSnapshot.regerr);
	}

	return assert_all;
}

bool EMCU_HW::CpuHalt()
{
	if (_comPortDbg)
	{
		_comPortDbg->write("h", 1);
		_comPortDbg->flush();
		_comPortDbg->write("p", 1);
		_comPortDbg->flush();

		return true;
	}

	return false;
}

bool EMCU_HW::CpuContinue()
{
	if (_comPortDbg)
	{
		return _comPortDbg->write("c", 1) == 1;
	}

	return false;
}

bool EMCU_HW::UartWrite(const QByteArray& data)
{
	if (_comPort)
	{
		_comPort->write(data);
		_comPort->flush();
		return true;
	}
	return false;
}

void EMCU_HW::ToggleBreakpoint(uint32_t address)
{
	if (!_comPortDbg)
		return;

	_expectedBreakpointAddress = _breakpoints.contains(address) ? 0xFFFFFFFFu : address;

	QByteArray command = "b" + QByteArray::number(_expectedBreakpointAddress, 16).rightJustified(8, '0').toUpper();

	_rxState = emcu_debug_rx_state_t::WAIT_BREAKPOINT_ACK;
	_rxBytes = 0;

	_comPortDbg->write(command);
	_comPortDbg->flush();
}

void EMCU_HW::Reset()
{
    if (!_comPortDbg)
        return;

    _comPortDbg->write("r", 1);
    _comPortDbg->flush();
}

QString EMCU_HW::CpuDisassembleInstruction(ecpu_instr_t* current, bool hex)
{
	QString disassembled = IEMCUBackend::CpuDisassembleInstruction(current, hex);
	return disassembled;
}

bool EMCU_HW::OpenComPort(QString comPort)
{
	_comPort = new QSerialPort();
	_comPort->setPortName(comPort);
	_comPort->setBaudRate(QSerialPort::Baud115200);
	_comPort->setParity(QSerialPort::NoParity);
	_comPort->setDataBits(QSerialPort::Data8);
	_comPort->setStopBits(QSerialPort::OneStop);
	_comPort->setFlowControl(QSerialPort::NoFlowControl);

	connect(_comPort, SIGNAL(readyRead()), this, SLOT(onComRx()));

	bool ret = _comPort->open(QSerialPort::OpenModeFlag::ReadWrite);

	_comPort->setDataTerminalReady(true);
	_comPort->setRequestToSend(true);

	if (ret)
	{
		return true;
	}
	else
	{
		disconnect(_comPort, SIGNAL(readyRead()), this, SLOT(onComRx()));
		_comPort->deleteLater();
		_comPort = nullptr;
		return false;
	}
}

bool EMCU_HW::OpenDbgPort(QString dbgPort)
{
	_comPortDbg = new QSerialPort();
	_comPortDbg->setPortName(dbgPort);
	_comPortDbg->setBaudRate(QSerialPort::Baud115200);
	_comPortDbg->setParity(QSerialPort::NoParity);
	_comPortDbg->setDataBits(QSerialPort::Data8);
	_comPortDbg->setStopBits(QSerialPort::OneStop);
	_comPortDbg->setFlowControl(QSerialPort::NoFlowControl);

	connect(_comPortDbg, SIGNAL(readyRead()), this, SLOT(onDbgRx()));

	bool ret = _comPortDbg->open(QSerialPort::OpenModeFlag::ReadWrite);

	_comPortDbg->setDataTerminalReady(true);
	_comPortDbg->setRequestToSend(true);

	if (ret)
	{
		return true;
	}
	else
	{
		disconnect(_comPortDbg, SIGNAL(readyRead()), this, SLOT(onDbgRx()));
		_comPortDbg->deleteLater();
		_comPortDbg = nullptr;
		return false;
	}
}

void EMCU_HW::onComRx()
{
    QByteArray qba = _comPort->readAll();
	emit uartRx(qba);
}

void EMCU_HW::onDbgRx()
{
	QByteArray qba = _comPortDbg->readAll();

	if (_rxState == emcu_debug_rx_state_t::IDLE)
	{
		printf("%s", qba.toStdString().c_str());
	}

	for (auto& byte : qba)
	{
		update_dbg_rx_fsm(byte);
	}
}

void EMCU_HW::update_dbg_rx_fsm(const quint8& byte_rx)
{
	static int _spKm1 = 0;
	static quint8 _rxBuffer[sizeof(emcu_debug_packet_t)];

	switch (_rxState)
	{
	case emcu_debug_rx_state_t::WAIT_SYNC:
		if (byte_rx == 's' || byte_rx == 'h')
		{
			_rxState = emcu_debug_rx_state_t::WAIT_DATA;
			_rxBytes = 0;
		}
		else if (byte_rx == 'b')
		{
			_rxState = emcu_debug_rx_state_t::WAIT_BREAKPOINT_HIT;
			_rxBytes = 0;
		}
		break;
	case emcu_debug_rx_state_t::WAIT_BREAKPOINT_ACK:
		_rxBuffer[_rxBytes++] = byte_rx;

		if (_rxBytes == 8)
		{
			bool ok;
			const uint32_t address = QByteArray(reinterpret_cast<const char*>(_rxBuffer), 8).toUInt(&ok, 16);

			if (ok && address == _expectedBreakpointAddress)
			{
				_breakpoints.clear();

				if (address != 0xFFFFFFFFu)
					_breakpoints.insert(address);
			}

			_rxBytes = 0;
			_rxState = emcu_debug_rx_state_t::WAIT_SYNC;
		}
		break;
	case emcu_debug_rx_state_t::WAIT_BREAKPOINT_HIT:
		_rxBuffer[_rxBytes++] = byte_rx;

		if (_rxBytes == 8)
		{
			bool ok;
			_reachedBreakpointAddress = QByteArray(reinterpret_cast<const char*>(_rxBuffer), 8).toUInt(&ok, 16);
			_rxBytes = 0;
			if (ok)
			{
				_rxState = emcu_debug_rx_state_t::WAIT_DATA;
				_comPortDbg->write("p", 1);
				_comPortDbg->flush();
			}
			else
			{
				_rxState = emcu_debug_rx_state_t::WAIT_SYNC;
			}
		}
		break;
	case emcu_debug_rx_state_t::WAIT_DATA:
		_rxBuffer[_rxBytes] = byte_rx;
		_rxBytes += 1;
		if (_rxBytes == sizeof(emcu_debug_packet_t))
		{
			_rxState = emcu_debug_rx_state_t::WAIT_SYNC;

			_spKm1 = _lastSnapshot.sp;

			std::memcpy(&_lastSnapshot, _rxBuffer, sizeof(emcu_debug_packet_t));

			_lastSnapshot.program_counter = qFromBigEndian(_lastSnapshot.program_counter);
			_lastSnapshot.op1 = qFromBigEndian(_lastSnapshot.op1);
			_lastSnapshot.op2 = qFromBigEndian(_lastSnapshot.op2);
			_lastSnapshot.op3 = qFromBigEndian(_lastSnapshot.op3);
			_lastSnapshot.regerr = qFromBigEndian(_lastSnapshot.regerr);
			_lastSnapshot.rf_read_data_1 = qFromBigEndian(_lastSnapshot.rf_read_data_1);
			_lastSnapshot.rf_read_data_2 = qFromBigEndian(_lastSnapshot.rf_read_data_2);
			_lastSnapshot.rf_read_addr_1 = qFromBigEndian<uint16_t>(_lastSnapshot.rf_read_addr_1);
			_lastSnapshot.rf_read_addr_2 = qFromBigEndian<uint16_t>(_lastSnapshot.rf_read_addr_2);
			_lastSnapshot.fp = qFromBigEndian(_lastSnapshot.fp);
			_lastSnapshot.sp = qFromBigEndian(_lastSnapshot.sp);
			_lastSnapshot.ra = qFromBigEndian(_lastSnapshot.ra);

			if (_lastSnapshot.rf_read_addr_1 < 64)
				_lastRegisters[_lastSnapshot.rf_read_addr_1] =
				_lastSnapshot.rf_read_data_1;

			if (_lastSnapshot.rf_read_addr_2 < 64)
				_lastRegisters[_lastSnapshot.rf_read_addr_2] =
				_lastSnapshot.rf_read_data_2;

			if (_lastSnapshot.sp > _spKm1)
			{
				emit stackPush(_spKm1, _lastSnapshot.op1 == 0x40 ? _lastSnapshot.ra :
									    _lastSnapshot.op1 > 63 ? 0 : _lastRegisters[_lastSnapshot.op1]);
			}
			
			if (_lastSnapshot.sp < _spKm1)
			{
				emit stackPop();
			}

			if (_lastSnapshot.program_counter == _expectedBreakpointAddress &&
				_expectedBreakpointAddress == _reachedBreakpointAddress &&
				_expectedBreakpointAddress != 0xffffffff)
			{
				emit breakpointHit();
			}
			else if (_lastSnapshot.program_counter == _reachedBreakpointAddress)
			{
				_comPortDbg->write("c", 1);
				_comPortDbg->flush();
			}
		}
		break;
	}
}