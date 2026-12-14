// EMCU_HW.cpp

#include "EMCU_HW.h"

#include <stdlib.h>
#include <QtCore/QtEndian>
#include <QFile>

EMCU_HW::EMCU_HW()
{
	_comPort = nullptr;
	_comPortDbg = nullptr;

	_lastSnapshot = { 0 };
	memset(&_lastRegisters, 0x00, sizeof(uint32_t) * 64);
	_returnAddress = 0;
	_framePointer = 0;
	_rxState = emcu_debug_rx_state_t::IDLE;
}

uint32_t EMCU_HW::MemoryRamSize()
{
	return RAM_SIZE;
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

uint32_t EMCU_HW::MemoryVMemBase()
{
	return VMEM_BASE;
}

uint32_t EMCU_HW::MemoryStackBase()
{
	return _framePointer;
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
	return _returnAddress;
}

uint32_t EMCU_HW::CpuFP()
{
	return _framePointer;
}

uint32_t EMCU_HW::CpuSP()
{
	return 0; // Not yet implemented verilog
}

uint32_t EMCU_HW::CpuErr()
{
	return 0; // Not yet implemented verilog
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
	ecpu_instr_t* current = new ecpu_instr_t;
	
	current->opcode = _lastSnapshot.opcode;
	current->op1.Val = _lastSnapshot.op1;
	current->op2.Val = _lastSnapshot.op2;
	current->op3.Val = _lastSnapshot.op3;

	return current;
}

ecpu_errcode_t EMCU_HW::CpuStep()
{
	ecpu_errcode_t assert_all = static_cast<ecpu_errcode_t>(ecpu_errcode_t::ERR_ILLG_INSTR  |
															ecpu_errcode_t::ERR_MLFM_INSTR  |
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

		return ecpu_errcode_t::ERR_NO_ERROR;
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
		_comPortDbg->write("c", 1);
		return true;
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

QString EMCU_HW::CpuDisassembleInstruction(ecpu_instr_t* current)
{
	QString disassembled = IEMCUBackend::CpuDisassembleInstruction(current);
	delete current;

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
	static int _rxBytes = 0;
	static quint8 _rxBuffer[sizeof(emcu_debug_packet_t)];

	switch (_rxState)
	{
	case emcu_debug_rx_state_t::WAIT_SYNC:
		if (byte_rx == 's' || byte_rx == 'h')
		{
			_rxState = emcu_debug_rx_state_t::WAIT_DATA;
			_rxBytes = 0;
		}
		break;
	case emcu_debug_rx_state_t::WAIT_DATA:
		_rxBuffer[_rxBytes] = byte_rx;
		_rxBytes += 1;
		if (_rxBytes == sizeof(emcu_debug_packet_t))
		{
			std::memcpy(&_lastSnapshot, _rxBuffer, sizeof(emcu_debug_packet_t));

			_lastSnapshot.program_counter = qFromBigEndian(_lastSnapshot.program_counter);
			_lastSnapshot.op1 = qFromBigEndian(_lastSnapshot.op1);
			_lastSnapshot.op2 = qFromBigEndian(_lastSnapshot.op2);
			_lastSnapshot.op3 = qFromBigEndian(_lastSnapshot.op3);
			_lastSnapshot.rf_read_data_1 = qFromBigEndian(_lastSnapshot.rf_read_data_1);
			_lastSnapshot.rf_read_data_2 = qFromBigEndian(_lastSnapshot.rf_read_data_2);

			if (_lastSnapshot.rf_read_addr_1 < 64)
				_lastRegisters[_lastSnapshot.rf_read_addr_1] =
				_lastSnapshot.rf_read_data_1;
			else if (_lastSnapshot.rf_read_addr_1 == 64)
			{
				_returnAddress = _lastSnapshot.rf_read_data_1;
			}
			else if (_lastSnapshot.rf_read_addr_1 == 128)
			{
				_framePointer = _lastSnapshot.rf_read_data_1;
			}

			if (_lastSnapshot.rf_read_addr_2 < 64)
				_lastRegisters[_lastSnapshot.rf_read_addr_2] =
				_lastSnapshot.rf_read_data_2;
			else if (_lastSnapshot.rf_read_addr_2 == 64)
			{
				_returnAddress = _lastSnapshot.rf_read_data_2;
			}
			else if (_lastSnapshot.rf_read_addr_2 == 128)
			{
				_framePointer = _lastSnapshot.rf_read_data_2;
			}


			_rxState = emcu_debug_rx_state_t::WAIT_SYNC;
		}
		break;
	}
}