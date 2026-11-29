#pragma once
#include <QObject>
#include <stdint.h>

#include "mem.h"
#include "cpu.h"

class Emulator : public QObject
{
	Q_OBJECT
public:
	enum CpuRegister
	{
		LOCAL = 0,
		GLOBAL = 1
	};

	Emulator();

	uint32_t MemoryDataSize();
	uint32_t MemoryTextSize();
	uint32_t MemoryVMemSize();
	uint32_t MemoryStackSize();
	uint32_t MemoryHeapSize();
	uint32_t MemoryTotalSize();

	uint32_t MemoryDataBase();
	uint32_t MemoryTextBase();
	uint32_t MemoryVMemBase();
	uint32_t MemoryStackBase();
	uint32_t MemoryHeapBase();

	uint32_t MemoryDataFree();
	uint32_t MemoryTextFree();
	uint32_t MemoryStackFree();
	uint32_t MemoryHeapFree();

	uint32_t MemoryGetVMemAt(uint8_t x, uint8_t y);
	const uint8_t* MemoryGetVMemPtr(); // Solo perchè per disegnare sennò ci vuole 20 anni

	emem_prog_err_t LoadElf(emem_elf_hdr_t* hdr);

	uint32_t CpuPC();
	uint32_t CpuRA();
	uint32_t CpuSP();
	uint32_t CpuErr();
	void	 CpuRegisters(CpuRegister type, uint32_t registers[32]);

	QString CpuDisassembleInstruction();

	ecpu_errcode_t CpuStep();
signals:
	void stackPush(uint32_t address, uint32_t value);
	void stackPop();
	void heapUpdate();
	void heapUpdateAddress(uint32_t address, uint32_t allocatedSize, uint32_t available);
	void vsync();

private:
	uint8_t* _memory;

	emem_prog_err_t example_program();
	QString reg_to_asm(uint32_t is_ra, uint32_t type, uint32_t number);
};
