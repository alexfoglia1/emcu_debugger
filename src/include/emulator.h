#pragma once
#include <QObject>
#include <stdint.h>

#include "IEMCUBackend.h"

class Emulator : public IEMCUBackend
{
	Q_OBJECT
public:

	Emulator();

	uint32_t MemoryRamSize() override;
	uint32_t MemoryRomSize() override;
	uint32_t MemoryVMemSize() override;
	uint32_t MemoryStackSize() override;
	uint32_t MemoryTotalSize() override;

	uint32_t MemoryRamBase() override;
	uint32_t MemoryRomBase() override;
	uint32_t MemoryVMemBase() override;
	uint32_t MemoryStackBase() override;

	uint8_t  MemoryVmemFlags() override;

	const uint8_t* MemoryGetVMemPtr() override; // Solo perchè per disegnare sennò ci vuole 20 anni

	emem_prog_err_t LoadElf(emem_elf_hdr_t* hdr) override;

	uint32_t CpuPC() override;
	uint32_t CpuRA() override;
	uint32_t CpuFP() override;
	uint32_t CpuSP() override;
	uint32_t CpuErr() override;
	void	 CpuRegisters(CpuRegister type, uint32_t registers[32]) override;

	QString CpuDisassembleInstruction(ecpu_instr_t* current) override;

	ecpu_errcode_t CpuStep();
	ecpu_instr_t* CurrentInstruction() override;
	bool PollUart();
	bool UartWrite(const QByteArray& data) override;

private:
	emem_elf_hdr_t* _firmware;
};
