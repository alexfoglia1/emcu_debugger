// emulator.cpp

#include "emulator.h"

#include <stdlib.h>

Emulator::Emulator()
{
	_memory = reinterpret_cast<uint8_t*>(malloc(TOTAL()));

	cpu_init();
	mem_init(_memory);
}

uint32_t Emulator::MemoryDataSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.data.size;
}

uint32_t Emulator::MemoryTextSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.text.size;
}

uint32_t Emulator::MemoryVMemSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.size;
}

uint32_t Emulator::MemoryStackSize()
{
	emem_elf_hdr_t elf;
	mem_read_elf_hdr(&elf);

	return elf.stack_size;
}

uint32_t Emulator::MemoryTotalSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.data.size + map.text.size + map.vmem.size;
}

uint32_t Emulator::MemoryDataBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.data.base;
}

uint32_t Emulator::MemoryTextBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.text.base;
}

uint32_t Emulator::MemoryVMemBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.vmem.base;
}

uint32_t Emulator::MemoryStackBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.stack.base;
}

uint32_t Emulator::MemoryDataFree()
{
	emem_elf_hdr_t elf;
	mem_read_elf_hdr(&elf);

	return MemoryDataSize() - elf.data_size;
}

uint32_t Emulator::MemoryTextFree()
{
	emem_elf_hdr_t elf;
	mem_read_elf_hdr(&elf);

	return MemoryTextSize() + elf.data_size - elf.elf_size;
}

emem_prog_err_t Emulator::LoadElf()
{
	return example_program();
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
	fetch();
	decode();
	execute();

	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	return static_cast<ecpu_errcode_t>(reg.error);
}

QString Emulator::CpuDisassembleInstruction()
{
	emem_map_t map;
	ecpu_reg_file_t reg;

	mem_read_map(&map);
	cpu_read_reg_file(&reg);

	ecpu_instr_t* current = reinterpret_cast<ecpu_instr_t*>(&map.text.segment[map.text.base + reg.pc]);

	// TODO : Modulo assembler ;)
	QString mnemonic = cpu_opcode_to_name(static_cast<ecpu_opcode_t>(current->opcode));

	QString op1 = QString::number(current->op1.Val);
	QString op2 = QString::number(current->op2.Val);
	QString op3 = QString::number(current->op3.Val);

	if (current->opcode == ERR ||
		current->opcode == NOP ||
		current->opcode == RST ||
		current->opcode == RET ||
		current->opcode == TST)
	{
		/** All op1, op2, op3 are unused **/
		op1 = "";
		op2 = "";
		op3 = "";
	}
	else if (current->opcode == SYS ||
		current->opcode == INT ||
		current->opcode == JMP ||
		current->opcode == JAL)
	{
		/** Op1 is immediate, other unused **/
		op2 = "";
		op3 = "";
	}
	else if (current->opcode == JEQ ||
		current->opcode == JNE ||
		current->opcode == JGT ||
		current->opcode == JLT)
	{
		/** Only op1 is immediate **/
		op2 = reg_to_asm(current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == LIM)
	{
		/** Only op2 is immediate, op3 unused **/
		op1 = reg_to_asm(current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op3 = "";
	}
	else if (current->opcode == NOT ||
		current->opcode == MOV ||
		current->opcode == SBY ||
		current->opcode == SWD ||
		current->opcode == SLN ||
		current->opcode == LBY ||
		current->opcode == LWD ||
		current->opcode == LLN)
	{
		/** Only op3 is immediate (unused) **/
		op3 = "";
		op1 = reg_to_asm(current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_type, current->op2.Reg.reg_number);
	}
	else if (current->opcode == SUM ||
		current->opcode == SUB ||
		current->opcode == MUL ||
		current->opcode == DIV ||
		current->opcode == NOR ||
		current->opcode == ORR ||
		current->opcode == AND ||
		current->opcode == XOR ||
		current->opcode == NND)
	{
		/** All operands are registers **/
		op1 = reg_to_asm(current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == PSH ||
		current->opcode == POP)
	{
		/** Only op2 and op3 are immediate (unused) **/
		op1 = reg_to_asm(current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = "";
		op3 = "";
	}
	else
	{
		/** Segfaulta prima...*/
		op1 = "ERR";
		op2 = "ERR";
		op3 = "ERR";
	}

	return QString("%1 %2 %3 %4").arg(mnemonic).arg(op1).arg(op2).arg(op3);
}

QString Emulator::reg_to_asm(uint32_t type, uint32_t number)
{
	return QString("%1%2").arg(type == 0 ? "L" : type == 1 ? "G" : "E").arg(number);
}


emem_prog_err_t Emulator::example_program()
{
	ecpu_instr_t* program = reinterpret_cast<ecpu_instr_t*>(malloc(2048 * sizeof(ecpu_instr_t)));

	for (int i = 0; i < 2048; i++)
	{
		program[i].op1.Val = 0x00;
		program[i].op2.Val = 0x00;
		program[i].op3.Val = 0x00;
	}

	// LIM G0 0x20000 (address of string1)
	program[0].opcode = LIM;
	program[0].op1.Reg.reg_number = 0x00;
	program[0].op1.Reg.reg_type = 0x01;
	program[0].op2.Val = DATA();

	// SYSCALL 0 (PRINT *(G0))
	program[1].opcode = SYS;
	program[1].op1.Val = 0x00;

	// LIM L0 1
	program[2].opcode = LIM;
	program[2].op1.Reg.reg_number = 0x00;
	program[2].op1.Reg.reg_type = 0x00;
	program[2].op2.Val = 1;

	// LIM L1 2
	program[3].opcode = LIM;
	program[3].op1.Reg.reg_number = 0x01;
	program[3].op1.Reg.reg_type = 0x00;
	program[3].op2.Val = 2;

	// PUSH L0 (PUSH 1)
	program[4].opcode = PSH;
	program[4].op1.Reg.reg_number = 0x00;
	program[4].op1.Reg.reg_type = 0x00;

	// PUSH L1 (PUSH 2)
	program[5].opcode = PSH;
	program[5].op1.Reg.reg_number = 0x01;
	program[5].op1.Reg.reg_type = 0x00;

	//JAL sum(a, b)
	program[6].opcode = JAL;
	program[6].op1.Val = 20 * sizeof(ecpu_instr_t);

	// LIM G0 0x2000F (Address of string2)
	program[7].opcode = LIM;
	program[7].op1.Reg.reg_number = 0x00;
	program[7].op1.Reg.reg_type = 0x01;
	program[7].op2.Val = DATA() + 19;

	// SYSCALL 0 (PRINT *(G0))
	program[8].opcode = SYS;
	program[8].op1.Val = 0x00;

	// RST
	program[9].opcode = RST;

	// Function sum(a, b)
	// POP L0 (1 to L0)
	program[20].opcode = POP;
	program[20].op1.Reg.reg_number = 0x00;
	program[20].op1.Reg.reg_type = 0x00;

	// POP L1 (2 to L1)
	program[21].opcode = POP;
	program[21].op1.Reg.reg_number = 0x01;
	program[21].op1.Reg.reg_type = 0x00;

	// SUM L2 L1 L0 (L2 = L1 + L0)
	program[22].opcode = SUM;
	program[22].op1.Reg.reg_number = 0x02;
	program[22].op1.Reg.reg_type = 0x00;
	program[22].op2.Reg.reg_number = 0x01;
	program[22].op2.Reg.reg_type = 0x00;
	program[22].op3.Reg.reg_number = 0x00;
	program[22].op3.Reg.reg_type = 0x00;

	// LIM L3 0x30000
	program[23].opcode = LIM;
	program[23].op1.Reg.reg_number = 0x03;
	program[23].op1.Reg.reg_type = 0x00;
	program[23].op2.Val = 0x30000;

	// LIM L4 0x30
	program[24].opcode = LIM;
	program[24].op1.Reg.reg_number = 0x04;
	program[24].op1.Reg.reg_type = 0x00;
	program[24].op2.Val = 0x30;

	// SUM L2 L2 L4 (Sum 0x30 to sum result to obtain printable ascii character)
	program[25].opcode = SUM;
	program[25].op1.Reg.reg_number = 0x02;
	program[25].op1.Reg.reg_type = 0x00;
	program[25].op2.Reg.reg_number = 0x02;
	program[25].op2.Reg.reg_type = 0x00;
	program[25].op3.Reg.reg_number = 0x04;
	program[25].op3.Reg.reg_type = 0x00;

	// SLN L3 L2 (Store to mem[L3] = mem[0x30000] <- L2 (sum result ascii character '3')
	program[26].opcode = SLN;
	program[26].op1.Reg.reg_number = 0x03;
	program[26].op1.Reg.reg_type = 0x00;
	program[26].op2.Reg.reg_number = 0x02;
	program[26].op2.Reg.reg_type = 0x00;

	// LIM G0 0x30000 (address of ascii character)
	program[27].opcode = LIM;
	program[27].op1.Reg.reg_number = 0x00;
	program[27].op1.Reg.reg_type = 0x01;
	program[27].op2.Val = 0x30000;

	// SYSCALL 0 (PRINT *(G0))
	program[28].opcode = SYS;
	program[28].op1.Val = 0x00;

	// RET (return to caller)
	program[29].opcode = RET;

	emem_elf_hdr_t my_elf;

	char strings[64] = "Hello, world!\n1+2=\0\nProgram ended!\n\0";

	char data[4096];
	memcpy(data, strings, 64);

	my_elf.elf_size = 2048 * sizeof(ecpu_instr_t) + sizeof(data);
	my_elf.data_size = sizeof(data);
	my_elf.stack_size = 32767;
	my_elf.data = reinterpret_cast<uint8_t*>(data);
	my_elf.text = reinterpret_cast<uint8_t*>(program);

	emem_prog_err_t error = mem_program(&my_elf);

	//if (error == EMEM_PROG_NO_ERROR)
	//{
	//	for (int i = 0; i < 20; i++)
	//	{
	//		fetch();
	//		decode();
	//		execute();
	//	}
	//}

	return error;
}