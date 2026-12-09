// emulator.cpp

#include "emulator.h"

#include <stdlib.h>
#include <QFile>

Emulator::Emulator()
{
	QFile file(":/firmware.eelf");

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
	
	EasyMCU_init(_firmware);
}

uint32_t Emulator::MemoryRamSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.size;
}

uint32_t Emulator::MemoryRomSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.rom.size;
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

uint32_t Emulator::MemoryTotalSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.size + map.rom.size + map.vmem.size + map.vmem_flags.size;
}

uint32_t Emulator::MemoryRamBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.ram.base;
}

uint32_t Emulator::MemoryRomBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.rom.base;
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

uint8_t Emulator::MemoryVmemFlags()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem_flags.segment[0];
}

const uint8_t* Emulator::MemoryGetVMemPtr()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.segment;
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
	ecpu_reg_file_t reg_km1;
	cpu_read_reg_file(&reg_km1);

	fetch();
	decode();
	execute();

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

	emem_map_t mem_k;
	mem_read_map(&mem_k);
	if (mem_k.vmem_flags.segment[0] & VMEM_FLAG_VSYNC)
	{
		mem_k.vmem_flags.segment[0] ^= VMEM_FLAG_VSYNC;
		emit vsync();
	}

	return static_cast<ecpu_errcode_t>(reg.error);
}

QString Emulator::CpuDisassembleInstruction()
{
	emem_map_t map;
	ecpu_reg_file_t reg;

	mem_read_map(&map);
	cpu_read_reg_file(&reg);

	ecpu_instr_t* current = reinterpret_cast<ecpu_instr_t*>(mem(reg.pc, emem_access_type_t::EMEM_READ));

	QString mnemonic = cpu_opcode_to_name(static_cast<ecpu_opcode_t>(current->opcode));
	mnemonic = mnemonic.toLower();

	QString op1 = QString::number(current->op1.Val);
	QString op2 = QString::number(current->op2.Val);
	QString op3 = QString::number(current->op3.Val);

	if (current->opcode == _ERR ||
		current->opcode == _NOP ||
		current->opcode == _RST ||
		current->opcode == _RET ||
		current->opcode == _TST)
	{
		/** All op1, op2, op3 are unused **/
		op1 = "";
		op2 = "";
		op3 = "";
	}
	else if (current->opcode == _SYS ||
		current->opcode == _INT ||
		current->opcode == _JMP ||
		current->opcode == _JAL)
	{
		/** Op1 is immediate, other unused **/
		op2 = "";
		op3 = "";
	}
	else if (current->opcode == _JEQ ||
		current->opcode == _JNE ||
		current->opcode == _JGT ||
		current->opcode == _JLT)
	{
		/** Only op1 is immediate **/
		op2 = reg_to_asm(current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_fp, current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == _LIM)
	{
		/** Only op2 is immediate, op3 unused **/
		op1 = reg_to_asm(current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op3 = "";
	}
	else if (current->opcode == _NOT ||
		current->opcode == _MOV ||
		current->opcode == _SBY ||
		current->opcode == _SWD ||
		current->opcode == _SLN ||
		current->opcode == _LBY ||
		current->opcode == _LWD ||
		current->opcode == _LLN)
	{
		/** Only op3 is immediate (unused) **/
		op3 = "";
		op1 = reg_to_asm(current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
	}
	else if (current->opcode == _SUM ||
		current->opcode == _SUB ||
		current->opcode == _MUL ||
		current->opcode == _DIV ||
		current->opcode == _NOR ||
		current->opcode == _ORR ||
		current->opcode == _AND ||
		current->opcode == _XOR ||
		current->opcode == _NND ||
		current->opcode == _SHL ||
		current->opcode == _SHR)
	{
		/** All operands are registers **/
		op1 = reg_to_asm(current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_fp, current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == _PSH ||
			 current->opcode == _POP ||
			 current->opcode == _JRG)
	{
		/** Only op2 and op3 are immediate (unused) **/
		op1 = reg_to_asm(current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = "";
		op3 = "";
	}
	else
	{
		/** Segfaulta prima...*/
		op1 = "err";
		op2 = "err";
		op3 = "err";
	}

	return QString("%1 %2 %3 %4").arg(mnemonic).arg(op1).arg(op2).arg(op3);
}

QString Emulator::reg_to_asm(uint32_t is_fp, uint32_t is_ra, uint32_t type, uint32_t number)
{
	return is_fp ? "fp" : is_ra ? "ra" : QString("%1%2").arg(type == 0 ? "l" : type == 1 ? "g" : "e").arg(number);
}
