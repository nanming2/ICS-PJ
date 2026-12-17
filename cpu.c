#include "cpu_common.h"

static const uint64_t INSN_LENGTH[12] = {
    1, 1, 2, 10, 10, 10, 2, 9, 9, 1, 2, 2
};

// TODO1: fetch
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    if (cpu->icode > I_POPQ) {
        cpu->stat = INS;
        return;
    }

    if (cpu->icode == I_HALT) {
        cpu->stat = HLT;
        return;
    }

    cpu->rA = RNONE;
    cpu->rB = RNONE;

    uint64_t len = INSN_LENGTH[cpu->icode];

    if (len == 2 || len == 10) {
        uint64_t regbyte = read_mem(cpu, cpu->pc + 1, 1);
        if (cpu->stat != AOK) return;
        cpu->rA = (int)(regbyte >> 4);
        cpu->rB = (int)(regbyte & 15);
    }

    if (len == 10) {
        cpu->valC = read_mem(cpu, cpu->pc + 2, 8);
        if (cpu->stat != AOK) return;
    } else if (len == 9) {
        cpu->valC = read_mem(cpu, cpu->pc + 1, 8);
        if (cpu->stat != AOK) return;
    }

    cpu->valP = cpu->pc + len;
}

// TODO2: decode
void decode(CPU *cpu)
{
    int srcA = RNONE;
    int srcB = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
    case I_RMMOVQ:
    case I_ALU:
    case I_PUSHQ:
        srcA = cpu->rA;
        break;
    case I_POPQ:
    case I_RET:
        srcA = RSP;
        break;
    default:
        break;
    }

    switch (cpu->icode) {
    case I_RMMOVQ:
    case I_MRMOVQ:
    case I_ALU:
        srcB = cpu->rB;
        break;
    case I_PUSHQ:
    case I_POPQ:
    case I_CALL:
    case I_RET:
        srcB = RSP;
        break;
    default:
        break;
    }

    cpu->valA = cpu->reg[srcA];
    cpu->valB = cpu->reg[srcB];
}

// TODO3: execute
void execute(CPU *cpu)
{
    uint64_t aluA = 0;
    uint64_t aluB = 0;
    int aluFun = 0;

    switch (cpu->icode) {
    case I_RRMOVQ:
        aluA = cpu->valA;
        aluB = 0;
        break;
    case I_IRMOVQ:
        aluA = cpu->valC;
        aluB = 0;
        break;
    case I_RMMOVQ:
    case I_MRMOVQ:
        aluA = cpu->valC;
        aluB = cpu->valB;
        break;
    case I_ALU:
        aluA = cpu->valA;
        aluB = cpu->valB;
        aluFun = cpu->ifun;
        break;
    case I_CALL:
    case I_PUSHQ:
        aluA = (uint64_t)-8;
        aluB = cpu->valB;
        break;
    case I_RET:
    case I_POPQ:
        aluA = 8;
        aluB = cpu->valB;
        break;
    default:
        break;
    }

    switch (aluFun) {
    case 1:
        cpu->valE = aluB - aluA;
        break;
    case 2:
        cpu->valE = aluB & aluA;
        break;
    case 3:
        cpu->valE = aluB ^ aluA;
        break;
    default:
        cpu->valE = aluB + aluA;
        break;
    }

    cpu->cnd = 0;
    if (cpu->icode == I_RRMOVQ || cpu->icode == I_JMP)
        cpu->cnd = check_cond(cpu, cpu->ifun);

    if (cpu->icode == I_ALU) {
        cpu->zf = (cpu->valE == 0);
        cpu->sf = (int)(cpu->valE >> 63);
        if (aluFun == 0) {
            cpu->of = (int)(((aluA ^ cpu->valE) & (aluB ^ cpu->valE)) >> 63);
        } else if (aluFun == 1) {
            cpu->of = (int)(((aluA ^ aluB) & (aluB ^ cpu->valE)) >> 63);
        } else {
            cpu->of = 0;
        }
    }
}

// TODO4: memory_stage
void memory_stage(CPU *cpu)
{
    cpu->valM = 0;

    switch (cpu->icode) {
    case I_RMMOVQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;
    case I_PUSHQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;
    case I_CALL:
        write_mem(cpu, cpu->valE, 8, cpu->valP);
        break;
    case I_MRMOVQ:
        cpu->valM = read_mem(cpu, cpu->valE, 8);
        break;
    case I_POPQ:
    case I_RET:
        cpu->valM = read_mem(cpu, cpu->valA, 8);
        break;
    default:
        break;
    }
}

// TODO5: write_back
void write_back(CPU *cpu)
{
    int dstE = RNONE;
    int dstM = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
        if (cpu->cnd)
            dstE = cpu->rB;
        break;
    case I_IRMOVQ:
    case I_ALU:
        dstE = cpu->rB;
        break;
    case I_PUSHQ:
    case I_POPQ:
    case I_CALL:
    case I_RET:
        dstE = RSP;
        break;
    default:
        break;
    }

    switch (cpu->icode) {
    case I_MRMOVQ:
    case I_POPQ:
        dstM = cpu->rA;
        break;
    default:
        break;
    }

    if (dstE != RNONE)
        cpu->reg[dstE] = cpu->valE;
    if (dstM != RNONE)
        cpu->reg[dstM] = cpu->valM;
}

// TODO6: update_pc
void update_pc(CPU *cpu)
{
    if (cpu->icode == I_JMP && cpu->cnd)
        cpu->pc = cpu->valC;
    else if (cpu->icode == I_CALL)
        cpu->pc = cpu->valC;
    else if (cpu->icode == I_RET)
        cpu->pc = cpu->valM;
    else
        cpu->pc = cpu->valP;
}
