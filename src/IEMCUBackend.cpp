// IEMCUBackend.cpp

#include "IEMCUBackend.h"

QString IEMCUBackend::CpuDisassembleInstruction(ecpu_instr_t* current)
{
	//emem_map_t map;
	//ecpu_reg_file_t reg;

	//mem_read_map(&map);
	//cpu_read_reg_file(&reg);

	//ecpu_instr_t* current = reinterpret_cast<ecpu_instr_t*>(mem(reg.pc, emem_access_type_t::EMEM_READ));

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
		op2 = reg_to_asm(current->op2.Reg.reg_sp, current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_sp, current->op3.Reg.reg_fp, current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == _LIM)
	{
		/** Only op2 is immediate, op3 unused **/
		op1 = reg_to_asm(current->op1.Reg.reg_sp, current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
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
		op1 = reg_to_asm(current->op1.Reg.reg_sp, current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_sp, current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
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
		current->opcode == _SHR ||
		current->opcode == _MCP ||
		current->opcode == _MST)
	{
		/** All operands are registers **/
		op1 = reg_to_asm(current->op1.Reg.reg_sp, current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
		op2 = reg_to_asm(current->op2.Reg.reg_sp, current->op2.Reg.reg_fp, current->op2.Reg.reg_ra, current->op2.Reg.reg_type, current->op2.Reg.reg_number);
		op3 = reg_to_asm(current->op3.Reg.reg_sp, current->op3.Reg.reg_fp, current->op3.Reg.reg_ra, current->op3.Reg.reg_type, current->op3.Reg.reg_number);
	}
	else if (current->opcode == _PSH ||
			 current->opcode == _POP ||
			 current->opcode == _JRG)
	{
		/** Only op2 and op3 are immediate (unused) **/
		op1 = reg_to_asm(current->op1.Reg.reg_sp, current->op1.Reg.reg_fp, current->op1.Reg.reg_ra, current->op1.Reg.reg_type, current->op1.Reg.reg_number);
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

QString IEMCUBackend::reg_to_asm(uint32_t is_sp, uint32_t is_fp, uint32_t is_ra, uint32_t type, uint32_t number)
{
	return is_sp ? "sp" : is_fp ? "fp" : is_ra ? "ra" : QString("%1%2").arg(type == 0 ? "l" : type == 1 ? "g" : "e").arg(number);
}
