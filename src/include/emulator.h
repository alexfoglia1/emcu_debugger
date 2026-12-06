#pragma once
#include <QObject>
#include <stdint.h>

#include "EasyMCU.h"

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

	uint32_t MemoryRamSize();
	uint32_t MemoryRomSize();
	uint32_t MemoryVMemSize();
	uint32_t MemoryStackSize();
	uint32_t MemoryTotalSize();

	uint32_t MemoryRamBase();
	uint32_t MemoryRomBase();
	uint32_t MemoryVMemBase();
	uint32_t MemoryStackBase();

	uint8_t  MemoryVmemFlags();

	const uint8_t* MemoryGetVMemPtr(); // Solo perchè per disegnare sennò ci vuole 20 anni

	emem_prog_err_t LoadElf(emem_elf_hdr_t* hdr);

	uint32_t CpuPC();
	uint32_t CpuRA();
	uint32_t CpuFP();
	uint32_t CpuSP();
	uint32_t CpuErr();
	void	 CpuRegisters(CpuRegister type, uint32_t registers[32]);

	QString CpuDisassembleInstruction();

	ecpu_errcode_t CpuStep();
signals:
	void stackPush(uint32_t address, uint32_t value);
	void stackPop();
	void vsync();

private:
	QString reg_to_asm(uint32_t is_fp, uint32_t is_ra, uint32_t type, uint32_t number);
	emem_elf_hdr_t* _firmware;
};
