#pragma once
#include <QObject>
#include <QTimer>
#include <QThread>
#include <QMutex>
#include <stdint.h>

#include "IEMCUBackend.h"

#include <queue>

class Emulator : public IEMCUBackend
{
	Q_OBJECT
public:

	Emulator();
	~Emulator();

	uint32_t MemoryRamSize() override;
	uint32_t MemorySDRamSize() override;
	uint32_t MemoryVMemSize() override;
	uint32_t MemoryStackSize() override;
	uint32_t MemoryPaletteSize() override;
	uint32_t MemoryTotalSize() override;

	uint32_t MemoryRamBase() override;
	uint32_t MemorySDRamBase() override;
	uint32_t MemoryVMemBase() override;
	uint32_t MemoryStackBase() override;
	uint32_t MemoryPaletteBase() override;

	const uint8_t* MemoryGetVMemPtr() override; // Solo perchè per disegnare sennò ci vuole 20 anni
	const uint8_t* MemoryGetPalettePtr() override; // Solo perchè per disegnare sennò ci vuole 20 anni

	emem_prog_err_t LoadElf(emem_elf_hdr_t* hdr) override;

	uint32_t CpuPC() override;
	uint32_t CpuRA() override;
	uint32_t CpuFP() override;
	uint32_t CpuSP() override;
	uint32_t CpuErr() override;
	void	 CpuRegisters(CpuRegister type, uint32_t registers[32]) override;

	QString CpuDisassembleInstruction(ecpu_instr_t* current, bool hex) override;

	ecpu_errcode_t CpuStep();
	ecpu_instr_t* CurrentInstruction() override;
	bool PollUart();
	bool UartWrite(const QByteArray& data) override;

private:
	emem_elf_hdr_t* _firmware;
	std::queue<uint8_t> _uartPendingTx;
	QTimer* _displayTimer;
	QThread* _displayThread;
	QMutex _displayMutex;
	QMutex _uartMutex;
};
