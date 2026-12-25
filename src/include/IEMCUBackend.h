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

	virtual uint32_t MemoryRamSize() { return 0; }
	virtual uint32_t MemorySDRamSize() { return 0; }
	virtual uint32_t MemoryVMemSize() { return 0; }
	virtual uint32_t MemoryStackSize() { return 0; }
	virtual uint32_t MemoryPaletteSize() { return 0; }
	virtual uint32_t MemoryTotalSize() { return 0; }

	virtual uint32_t MemoryRamBase() { return 0; }
	virtual uint32_t MemorySDRamBase() { return 0; }
	virtual uint32_t MemoryVMemBase() { return 0; }
	virtual uint32_t MemoryStackBase() { return 0; }
	virtual uint32_t MemoryPaletteBase() { return 0; }

	virtual uint32_t MemoryBootloaderBase() { return emem_reserved_addr_t::MEM_ADDR_BOOTLOADER_BASE; }
	virtual uint32_t MemoryBootloaderSize() { return emem_reserved_addr_t::MEM_ADDR_BOOT_RXBUF_END - emem_reserved_addr_t::MEM_ADDR_BOOTLOADER_BASE + 1; }
	virtual uint32_t MemoryIvtBase() { return emem_reserved_addr_t::MEM_ADDR_IVT_BASE; }
	virtual uint32_t MemoryIvtSize() { return emem_reserved_addr_t::MEM_ADDR_IVT_END - emem_reserved_addr_t::MEM_ADDR_IVT_BASE + 1; }
	virtual uint32_t MemoryAppBase() { return emem_reserved_addr_t::MEM_ADDR_APP_BASE; };

	virtual const uint8_t* MemoryGetVMemPtr() { return NULL; }; // Solo perchè per disegnare sennò ci vuole 20 anni
	virtual const uint8_t* MemoryGetPalettePtr() { return NULL; }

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
