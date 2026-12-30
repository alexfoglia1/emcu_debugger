#pragma once
#include <QObject>
#include <stdint.h>
#include <QSerialPort>

#include "IEMCUBackend.h"

#pragma pack(push, 1)

typedef struct
{
	uint32_t program_counter;
	uint8_t  opcode;
	uint32_t op1;
	uint32_t op2;
	uint32_t op3;
	uint32_t regerr;
	uint32_t rf_read_data_1;
	uint32_t rf_read_data_2;
	uint16_t rf_read_addr_1;
	uint16_t rf_read_addr_2;
	uint32_t ra;
	uint32_t sp;
	uint32_t fp;
} emcu_debug_packet_t;

#pragma pack(pop)

class EMCU_HW : public IEMCUBackend
{
	Q_OBJECT
public:
	enum emcu_debug_rx_state_t : quint8
	{
		IDLE = 0,
		WAIT_SYNC = IDLE,
		WAIT_DATA,
		WAIT_BREAKPOINT_ACK,
		WAIT_BREAKPOINT_HIT,
	};

	EMCU_HW();

	bool OpenComPort(QString comPort);
	bool OpenDbgPort(QString dbgPort);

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
	ecpu_instr_t* CurrentInstruction() override;

	QString CpuDisassembleInstruction(ecpu_instr_t* current, bool hex) override;

    ecpu_errcode_t CpuStep() override;

	bool CpuHalt();
	bool CpuContinue();
	bool UartWrite(const QByteArray& data) override;
	void ToggleBreakpoint(uint32_t address) override;
    void Reset() override;
private:
	QSerialPort* _comPortDbg;
	QSerialPort* _comPort;
	emcu_debug_packet_t _lastSnapshot;
	uint32_t _lastRegisters[64];
	emcu_debug_rx_state_t _rxState;
	uint32_t _expectedBreakpointAddress;
	uint32_t _reachedBreakpointAddress;
	uint32_t _rxBytes;

	void update_dbg_rx_fsm(const quint8& byte_rx);

private slots:
	void onComRx();
	void onDbgRx();
};
