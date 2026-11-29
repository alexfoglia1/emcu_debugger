// emulator.cpp

#include "emulator.h"

#include <stdlib.h>

Emulator::Emulator()
{
	_memory = reinterpret_cast<uint8_t*>(malloc(TOTAL()));

	if (_memory)
	{
		memset(_memory, 0x00, TOTAL());

		cpu_init();
		mem_init(_memory);
	}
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

uint32_t Emulator::MemoryHeapSize()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.heap.size;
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

uint32_t Emulator::MemoryHeapBase()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.heap.base;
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

uint32_t Emulator::MemoryStackFree()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.stack.size - CpuSP();
}

uint32_t Emulator::MemoryHeapFree()
{
	emem_map_t map;
	mem_read_map(&map);

	return map.heap.free;
}

uint32_t Emulator::MemoryGetVMemAt(uint8_t x, uint8_t y)
{
	emem_map_t map;
	mem_read_map(&map);

	uint32_t stride = mem_vmem_stride();
	uint32_t offset = y * stride + (x * 3);

	uint32_t px = 0;
	if (offset < MemoryVMemSize())
	{
		uint8_t* p_px = reinterpret_cast<uint8_t*>(&map.vmem.segment[offset]);
		px = *reinterpret_cast<uint32_t*>(p_px) & 0x00FFFFFF;
	}

	return px;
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
	//return example_program();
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
	ecpu_reg_file_t reg_km1;
	cpu_read_reg_file(&reg_km1);

	emem_map_t mem_km1;
	mem_read_map(&mem_km1);

	fetch();
	decode();
	execute();

	ecpu_reg_file_t reg;
	cpu_read_reg_file(&reg);

	emem_map_t mem;
	mem_read_map(&mem);

	if (reg.sp > reg_km1.sp)
	{
		/** Pushed to stack **/
		emit stackPush(mem.stack.base + reg.sp - sizeof(uint32_t), *reinterpret_cast<uint32_t*>(stack(reg.sp - sizeof(uint32_t))));
	}
	else if (reg.sp < reg_km1.sp)
	{
		emem_map_t mem;
		mem_read_map(&mem);

		/** Popped from stack **/
		emit stackPop();
	}

	if (mem_km1.heap.free != mem.heap.free)
	{
		emit heapUpdate();

		uint32_t heap_highest = mem_heap_highest_address();
		uint32_t* heap_map = new uint32_t[heap_highest];
		mem_read_heap_map(heap_map, heap_highest);

		emem_map_t mem;
		mem_read_map(&mem);

		uint32_t heap_usage = 0;
		for (int i = 0; i < heap_highest; i++)
		{
			if (heap_map[i] != 0xFFFFFFFF && heap_map[i] > 0)
			{
				heap_usage += heap_map[i];
				emit heapUpdateAddress(mem.heap.base + i, heap_map[i], mem.heap.size - heap_usage);
			}
		}

		delete[] heap_map;
	}

	if (mem.vmem.free == 0)
	{
		mem_vmem_set_dirty(false);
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
		op2 = reg_to_asm(current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == LIM)
	{
		/** Only op2 is immediate, op3 unused **/
		op1 = reg_to_asm(current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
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
		op1 = reg_to_asm(current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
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
		op1 = reg_to_asm(current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == PSH ||
			 current->opcode == POP ||
			 current->opcode == MFR)
	{
		/** Only op2 and op3 are immediate (unused) **/
		op1 = reg_to_asm(current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = "";
		op3 = "";
	}
	else if (current->opcode == MAL)
	{
		/** op1 is register, op2 immediate, op3 unused **/
		op1 = reg_to_asm(current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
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

QString Emulator::reg_to_asm(uint32_t is_ra, uint32_t type, uint32_t number)
{
	return is_ra ? "RA" : QString("%1%2").arg(type == 0 ? "L" : type == 1 ? "G" : "E").arg(number);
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

	// LIM L4 0
	program[9].opcode = LIM;
	program[9].op1.Reg.reg_number = 0x04;
	program[9].op1.Reg.reg_type = 0x00;
	program[9].op2.Val = 0;

	// LIM L5 0xFF00FF
	program[10].opcode = LIM;
	program[10].op1.Reg.reg_number = 0x05;
	program[10].op1.Reg.reg_type = 0x00;
	program[10].op2.Val = 0xFF00FF;

	// LIM L6 1
	program[11].opcode = LIM;
	program[11].op1.Reg.reg_number = 0x06;
	program[11].op1.Reg.reg_type = 0x00;
	program[11].op2.Val = 1;

	// LIM L7 4096
	program[12].opcode = LIM;
	program[12].op1.Reg.reg_number = 0x07;
	program[12].op1.Reg.reg_type = 0x00;
	program[12].op2.Val = 4096;

	// LIM L8 0x60000 + 3*4096 (pointer to framebuffer)
	program[13].opcode = LIM;
	program[13].op1.Reg.reg_number = 0x08;
	program[13].op1.Reg.reg_type = 0x00;
	program[13].op2.Val = VMEM() + 3*4096;

	// LIM L9 3
	program[14].opcode = LIM;
	program[14].op1.Reg.reg_number = 0x09;
	program[14].op1.Reg.reg_type = 0x00;
	program[14].op2.Val = 3;

	// SLN L8 L5 (Store to mem[L8] = L5 (set pixel magenta)
	program[15].opcode = SLN;
	program[15].op1.Reg.reg_number = 0x08;
	program[15].op1.Reg.reg_type = 0x00;
	program[15].op2.Reg.reg_number = 0x05;
	program[15].op2.Reg.reg_type = 0x00;

	// SUM L4 L4 L6 (Increment by 1 counter)
	program[16].opcode = SUM;
	program[16].op1.Reg.reg_number = 0x04;
	program[16].op1.Reg.reg_type = 0x00;
	program[16].op2.Reg.reg_number = 0x04;
	program[16].op2.Reg.reg_type = 0x00;
	program[16].op3.Reg.reg_number = 0x06;
	program[16].op3.Reg.reg_type = 0x00;

	// SUM L8 L8 L9 (Increment by 3 pointer to vmem)
	program[17].opcode = SUM;
	program[17].op1.Reg.reg_number = 0x08;
	program[17].op1.Reg.reg_type = 0x00;
	program[17].op2.Reg.reg_number = 0x08;
	program[17].op2.Reg.reg_type = 0x00;
	program[17].op3.Reg.reg_number = 0x09;
	program[17].op3.Reg.reg_type = 0x00;

	// JLT 15 * sizeof(ecpu_instr_t) L4 L7 (jump to loop start if counter < L7 = 4096)
	program[18].opcode = JLT;
	program[18].op1.Val = 15 * sizeof(ecpu_instr_t);
	program[18].op2.Reg.reg_number = 0x04;
	program[18].op2.Reg.reg_type = 0x00;
	program[18].op3.Reg.reg_number = 0x07;
	program[18].op3.Reg.reg_type = 0x00;

	// RST
	program[19].opcode = RST;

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

	// PSH RA
	program[29].opcode = PSH;
	program[29].op1.Reg.reg_ra = 1;

	// JAL heap_test
	program[30].opcode = JAL;
	program[30].op1.Val = 40 * sizeof(ecpu_instr_t);

	// POP RA
	program[31].opcode = POP;
	program[31].op1.Reg.reg_ra = 1;

	// RET (return to caller)
	program[32].opcode = RET;

	// Function heap_test()
	// MAL L16 32
	program[40].opcode = MAL;
	program[40].op1.Reg.reg_number = 16;
	program[40].op1.Reg.reg_type = 0;
	program[40].op2.Val = 32;

	// MAL L17 16
	program[41].opcode = MAL;
	program[41].op1.Reg.reg_number = 17;
	program[41].op1.Reg.reg_type = 0;
	program[41].op2.Val = 16;

	// MAL L18 64
	program[42].opcode = MAL;
	program[42].op1.Reg.reg_number = 18;
	program[42].op1.Reg.reg_type = 0;
	program[42].op2.Val = 64;

	// FREE L17
	program[43].opcode = MFR;
	program[43].op1.Reg.reg_number = 17;
	program[43].op1.Reg.reg_type = 0;

	// FREE L16
	program[44].opcode = MFR;
	program[44].op1.Reg.reg_number = 16;
	program[44].op1.Reg.reg_type = 0;

	// FREE L18
	program[45].opcode = MFR;
	program[45].op1.Reg.reg_number = 18;
	program[45].op1.Reg.reg_type = 0;

	// TEST ERRORS
	// LIM L20 0
	program[46].opcode = LIM;
	program[46].op1.Reg.reg_number = 20;
	program[46].op1.Reg.reg_type = 0;
	program[46].op2.Val = 0;

	// DIV L1 L1 L20
	program[47].opcode = DIV;
	program[47].op1.Reg.reg_number = 0x01;
	program[47].op1.Reg.reg_type   = 0x00;
	program[47].op2.Reg.reg_number = 0x01;
	program[47].op2.Reg.reg_type   = 0x00;
	program[47].op3.Reg.reg_number = 20;
	program[47].op3.Reg.reg_type   = 0;

	// LIM L21 max int32
	program[48].opcode = LIM;
	program[48].op1.Reg.reg_number = 21;
	program[48].op1.Reg.reg_type = 0;
	program[48].op2.Val = INT32_MAX;

	// LIM L22 min int32
	program[49].opcode = LIM;
	program[49].op1.Reg.reg_number = 22;
	program[49].op1.Reg.reg_type = 0;
	program[49].op2.Val = INT32_MIN;

	// LIM L23 1
	program[50].opcode = LIM;
	program[50].op1.Reg.reg_number = 23;
	program[50].op1.Reg.reg_type = 0;
	program[50].op2.Val = 1;

	// SUM L21 L21 L23
	program[51].opcode = SUM;
	program[51].op1.Reg.reg_number = 21;
	program[51].op1.Reg.reg_type = 0x00;
	program[51].op2.Reg.reg_number = 21;
	program[51].op2.Reg.reg_type = 0x00;
	program[51].op3.Reg.reg_number = 23;
	program[51].op3.Reg.reg_type = 0;

	// SUB L22 L22 L23
	program[52].opcode = SUB;
	program[52].op1.Reg.reg_number = 22;
	program[52].op1.Reg.reg_type = 0x00;
	program[52].op2.Reg.reg_number = 22;
	program[52].op2.Reg.reg_type = 0x00;
	program[52].op3.Reg.reg_number = 23;
	program[52].op3.Reg.reg_type = 0;

	// RET (return to caller)
	program[53].opcode = RET;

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