#pragma once
#pragma once
#include <QObject>
#include <stdint.h>

#include "EMCU.h"

class IEMCUBackend : public QObject
{
	Q_OBJECT
public:
	enum CpuRegister
	{
		LOCAL = 0,
		GLOBAL = 1
	};

	IEMCUBackend() {};

	virtual uint32_t MemoryRamSize() { return 0; };
	virtual uint32_t MemoryRomSize() { return 0; };
	virtual uint32_t MemoryVMemSize() { return 0; };
	virtual uint32_t MemoryStackSize() { return 0; };
	virtual uint32_t MemoryTotalSize() { return 0; };

	virtual uint32_t MemoryRamBase() { return 0; };
	virtual uint32_t MemoryRomBase() { return 0; };
	virtual uint32_t MemoryVMemBase() { return 0; };
	virtual uint32_t MemoryStackBase() { return 0; };

	virtual uint8_t  MemoryVmemFlags() { return 0; };

	virtual const uint8_t* MemoryGetVMemPtr() { return NULL; }; // Solo perchè per disegnare sennò ci vuole 20 anni

	virtual emem_prog_err_t LoadElf(emem_elf_hdr_t* hdr) { return emem_prog_err_t::EMEM_PROG_NO_ERROR; };

	virtual uint32_t CpuPC() { return 0; };
	virtual uint32_t CpuRA() { return 0; };
	virtual uint32_t CpuFP() { return 0; };
	virtual uint32_t CpuSP() { return 0;  };
	virtual uint32_t CpuErr() { return 0;  };
	virtual void	 CpuRegisters(CpuRegister type, uint32_t registers[32]) {};

	virtual QString CpuDisassembleInstruction (ecpu_instr_t* current);

	virtual ecpu_errcode_t CpuStep() { return ecpu_errcode_t::ERR_NO_ERROR; };
	virtual ecpu_instr_t* CurrentInstruction() { return NULL; };
	virtual bool UartWrite(const QByteArray& data) { return false; }
signals:
	void stackPush(uint32_t address, uint32_t value);
	void stackPop();
	void vsync();
	void uartRx(QByteArray data);

private:
	QString reg_to_asm(uint32_t is_sp, uint32_t is_fp, uint32_t is_ra, uint32_t type, uint32_t number);
};
