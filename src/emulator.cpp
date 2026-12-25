// emulator.cpp

#include "emulator.h"

#include <stdlib.h>
#include <QFile>

Emulator::Emulator()
{
	QFile file(":/bootloader.eelf");

	if (!file.open(QIODevice::ReadOnly))
		return;

	QByteArray firmware = file.readAll();
	file.close();

	_firmware = new emem_elf_hdr_t;

	emem_elf_hdr_t* loaded = reinterpret_cast<emem_elf_hdr_t*>(firmware.data());

	_firmware->data = new uint8_t[loaded->data_size];
	_firmware->text = new uint8_t[loaded->elf_size - loaded->data_size];

	_firmware->data_size = loaded->data_size;
	_firmware->data_base = loaded->data_base;
	_firmware->elf_size = loaded->elf_size;
	_firmware->text_base = loaded->text_base;

	const uint8_t* payload = reinterpret_cast<const uint8_t*>(firmware.constData()) + 16;

	std::memcpy(_firmware->text, payload, loaded->elf_size - loaded->data_size);
	std::memcpy(_firmware->data, payload + loaded->elf_size - loaded->data_size, _firmware->data_size);

	EMCU_init(_firmware);

	_displayTimer = new QTimer();
	_displayTimer->setTimerType(Qt::PreciseTimer);
	_displayTimer->setInterval(16); // 60 HZ VGA

	connect(_displayTimer, &QTimer::timeout, [=]() {
		if (_displayMutex.tryLock(16))
		{
			EMCU_SetVBlank();
			emit this->vsync();
			_displayMutex.unlock();
		}
	});

	_displayTimer->start();
}

uint32_t Emulator::MemoryRamSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.size;
}

uint32_t Emulator::MemorySDRamSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.sdram.size;
}

uint32_t Emulator::MemoryVMemSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.size;
}

uint32_t Emulator::MemoryStackSize()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.sp;
}

uint32_t Emulator::MemoryPaletteSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.palette.size;
}

uint32_t Emulator::MemoryTotalSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.size + map.vmem.size + map.palette.size + map.sdram.size;
}

uint32_t Emulator::MemoryRamBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.base;
}

uint32_t Emulator::MemorySDRamBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.sdram.base;
}

uint32_t Emulator::MemoryVMemBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.base;
}

uint32_t Emulator::MemoryStackBase()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.fp;
}

uint32_t Emulator::MemoryPaletteBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.palette.base;
}

const uint8_t* Emulator::MemoryGetVMemPtr()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.segment;
}

const uint8_t* Emulator::MemoryGetPalettePtr()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.palette.segment;
}

emem_prog_err_t Emulator::LoadElf(emem_elf_hdr_t* elf)
{
	emem_prog_err_t error = mem_program(elf);

	return error;
}

uint32_t Emulator::CpuPC()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.pc;
}

uint32_t Emulator::CpuRA()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.ra;
}

uint32_t Emulator::CpuFP()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.fp;
}

uint32_t Emulator::CpuSP()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.sp;
}

uint32_t Emulator::CpuErr()
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return reg.error;
}

void Emulator::CpuRegisters(Emulator::CpuRegister type, uint32_t registers[32])
{
	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	for (uint8_t i = 0; i < 32; i++)
	{
		switch (type)
		{
		case Emulator::CpuRegister::LOCAL:
			registers[i] = reg.registers[0][i];
			break;
		case Emulator::CpuRegister::GLOBAL:
			registers[i] = reg.registers[1][i];
			break;
		default:
			registers[i] = 0;
			break;
		}
	}
}

ecpu_errcode_t Emulator::CpuStep()
{
	_uartMutex.lock();
	if (!_uartPendingTx.empty() && EMCU_UartRxAvailable() < 255)
	{
		EMCU_ReceiveSerialByte(_uartPendingTx.front());
		_uartPendingTx.pop();
	}
	_uartMutex.unlock();

	ecpu_reg_file_t reg_km1;
	cpu_read_reg_file(&reg_km1);

	fetch();
	decode();

	_displayMutex.lock();
		execute();
	_displayMutex.unlock();

	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	if (reg.sp > reg_km1.sp)
	{
		/** Pushed to stack **/
		emit stackPush(reg.fp + reg.sp - sizeof(uint32_t), *reinterpret_cast<uint32_t*>(mem(reg.fp + reg.sp - sizeof(uint32_t), emem_access_type_t::EMEM_READ)));
	}
	else if (reg.sp < reg_km1.sp)
	{
		/** Popped from stack **/
		emit stackPop();
	}

	return static_cast<ecpu_errcode_t>(reg.error);
}

QString Emulator::CpuDisassembleInstruction(ecpu_instr_t* current)
{
	return IEMCUBackend::CpuDisassembleInstruction(current);
}

ecpu_instr_t* Emulator::CurrentInstruction()
{
	emem_map_t map;
	ecpu_reg_file_t reg;

	mem_read_map(&map);
	cpu_read_reg_file(&reg);

	ecpu_instr_t* current = reinterpret_cast<ecpu_instr_t*>(mem(reg.pc, emem_access_type_t::EMEM_READ));
	return current;
}

bool Emulator::PollUart()
{
	QByteArray data;

	for (int i = 0; i < 256; i++)
	{
		bool readDone = false;
		uint8_t byte = EMCU_TransmitSerialByte(&readDone);

		if (!readDone)
			break;

		data.append(static_cast<char>(byte));
	}

	if (data.isEmpty())
		return false;

	emit uartRx(data);

	return true;
}


bool Emulator::UartWrite(const QByteArray& data)
{
	_uartMutex.lock();
	for (char byte : data)
		_uartPendingTx.push(static_cast<uint8_t>(byte));
	_uartMutex.unlock();
	return true;
}
