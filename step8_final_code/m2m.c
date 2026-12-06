#include "m2m.h"

const char *MNEMONICS[NB_OPCODES] = {
    "LDA", "STA", "ADA", "SBA", "LDX",
    "STX", "ADX", "SBX", "CPA", "CPX", "BRI",
    "BZT", "BZF", "BNT", "BNF", "INP", "OUT", "STP"
};

const bool ALLOWED_MODES[NB_OPCODES][4] = {
    [LDA] = {true,  true,  true,  true},
    [STA] = {false, true,  true,  true},
    [ADA] = {true,  true,  true,  true},
    [SBA] = {true,  true,  true,  true},
    [LDX] = {true,  true,  true,  true},
    [STX] = {false, true,  true,  true},
    [ADX] = {true,  true,  true,  true},
    [SBX] = {true,  true,  true,  true},
    [CPA] = {true,  true,  true,  true},
    [CPX] = {true,  true,  true,  true},
    [BRI] = {true,  true,  true,  true},
    [BZT] = {true,  true,  true,  true},
    [BZF] = {true,  true,  true,  true},
    [BNT] = {true,  true,  true,  true},
    [BNF] = {true,  true,  true,  true},
    [INP] = {true,  false, false, false},
    [OUT] = {true,  false, false, false},
    [STP] = {true,  false, false, false}
};

ErrorCode decode_instruction(uint16_t raw, Instruction *inst) {
    uint16_t op   = raw & 0x1F;          // Bits 0 à 4
    uint16_t mode = (raw >> 5) & 0x03;   // Bits 5 à 6
    uint16_t val  = (raw >> 7) & 0x1FF;  // Bits 7 à 15

    if (op >= NB_OPCODES) {
        return ERR_OPCODE;
    }
    if (!ALLOWED_MODES[op][mode]) {
        return ERR_ADDR_MODE;
    }

    inst->opcode = op;
    inst->mode   = mode;

    // signe sur 9 bits (uniquement en immédiat)
    if (mode == ADDR_IMM && (val & 0x100)) {
        inst->operand = val - 512;
    } else {
        inst->operand = val;
    }
    return ERR_OK;
}

uint16_t encode_instruction(Instruction *inst) {
    uint16_t word;

    word = inst->opcode;
    word = word | (inst->mode << 5);
    word = word | ((inst->operand & 0x1FF) << 7);   // 9 bits (complément à deux si négatif)
    return word;
}
