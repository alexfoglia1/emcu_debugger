// emulator.cpp

#include "emulator.h"

#include <stdlib.h>
#include <QFile>
#include <QApplication>
#include <cstring>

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
	_displayTimer->setInterval(8); // 60 HZ VGA

	connect(_displayTimer, &QTimer::timeout, [=]() {
		emem_map_t map;
		mem_read_map(&map);

		if (_displayMutex.tryLock(16))
		{
			EMCU_SetVBlank(1);
			EMCU_Sleep(8);
			emit this->vsync();
			_displayMutex.unlock();
			EMCU_SetVBlank(0);
		}
		
	});

	_displayThread = new QThread();
	connect(_displayThread, SIGNAL(started()), _displayTimer, SLOT(start()));
	_displayTimer->moveToThread(_displayThread);

	emem_map_t memory_map;
	mem_read_map(&memory_map);

	_hardwareSymbols =
	{
		{memory_map.ram.base,		"RAM_BASE"},
		{memory_map.sdram.base,		"SDRAM_BASE"},
		{memory_map.ram.max,		"RAM_MAX"},
		{memory_map.sdram.max,		"SDRAM_MAX"},
		{memory_map.palette.base,	"PALETTE_BASE"},
		{memory_map.vmem.base,		"VMEM_BASE"},
		{memory_map.palette.max,	"PALETTE_MAX"},
		{memory_map.vmem.max,		"VMEM_MAX"},
		{memory_map.uart.base,		"UART_IO"},
		{memory_map.uart.base + 1,  "UART_RXLEN"},
		{memory_map.uart.base + 2,  "UART_TXLEN"},
		{memory_map.ticks.base,		"TICKS[7:0]"},
		{memory_map.ticks.base + 1,	"TICKS[15:8]"},
		{memory_map.ticks.base + 2,	"TICKS[23:16]"},
		{memory_map.ticks.base + 3,	"TICKS[31:24]"},
		{memory_map.pspad.base,		"PSPAD[7:0]"},
		{memory_map.pspad.base + 1,	"PSPAD[15:8]"},
		{memory_map.vblank.base,	"VBLANK"},
		{memory_map.tone.base,		"TONE[7:0]"},
		{memory_map.tone.base + 1,	"TONE[15:8]"}
	};

	_softwareSymbols =
	{
		{MEM_ADDR_BOOTLOADER_END,	"BOOTLOADER_MAX"},
		{MEM_ADDR_IVT_BASE,			"IVT_BASE"},
		{MEM_ADDR_IVT_END,			"IVT_MAX"},
		{0x00000FA0u,				"BOOT_ELF_MEM_DEST_ADDR"},
		{0x00000FAFu,				"BOOT_ELF_HEADER_MAX"},
		{0x00000FF0u,				"BOOT_PRINT_BUFFER_ADDR"},
		{MEM_ADDR_APP_BASE,			"APP_BASE_ADDR"}
	};

	_displayThread->start();
}

Emulator::~Emulator()
{
	if (_displayThread->isRunning())
	{
		QMetaObject::invokeMethod(_displayTimer, "stop", Qt::BlockingQueuedConnection);
		_displayThread->quit();
		_displayThread->wait();
	}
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

	if (_breakpoints.contains(reg_km1.pc))
	{
		emit breakpointHit();
		return ecpu_errcode_t::ERR_NO_ERROR;
	}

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

QString Emulator::CpuDisassembleInstruction(ecpu_instr_t* current, bool hex)
{
	return IEMCUBackend::CpuDisassembleInstruction(current, hex);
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
