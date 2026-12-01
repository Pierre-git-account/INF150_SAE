#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

/*
 * Définition de la structure
 */

// opcode
typedef enum {
    LDA = 0, STA, ADA, SBA, LDX, STX, ADX, SBX, CPA, CPX, BRI, BZT, BZF, BNT, BNF, INP, OUT, STP, NB_OPCODES
} Opcode;

// mode d'adressage
typedef enum {
    ADDR_IMM = 0, // Immédiat (00)
    ADDR_DIR = 1, // Direct   (01)
    ADDR_IND = 2, // Indirect (10)
    ADDR_IDX = 3  // Indexé   (11)
} AddrMode;

// code d'erreur
typedef enum {
    ERR_OK = 0,
    ERR_OPCODE,
    ERR_ADDR_MODE
} ErrorCode;

// tableau indiquant les modes d'adressages autorisés pour chaque instruction (opcode)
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

// structure d'une instruction décodée
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;
} Instruction;

/*
 * Accès aux données
 */
 
ErrorCode decode_instruction(uint16_t raw, Instruction *inst) {
    // Extraction des champs par masques et décalages binaires
    uint16_t op   = raw & 0x1F;          // Bits 0 à 4  (5 bits -> masque 0b11111)
    uint16_t mode = (raw >> 5) & 0x03;   // Bits 5 à 6  (2 bits -> masque 0b11)
    uint16_t val  = (raw >> 7) & 0x1FF;  // Bits 7 à 15 (9 bits -> masque 0b111111111)

    // Vérification du code opération
    if (op >= NB_OPCODES) {
        return ERR_OPCODE;
    }

    // Vérification du mode d'adressage pour cette opération
    if (!ALLOWED_MODES[op][mode]) {
        return ERR_ADDR_MODE;
    }

    // Remplissage de la structure
    inst->opcode = op;
    inst->mode   = mode;

    // Gestion du signe sur 9 bits (uniquement utile en mode immédiat)
    if (mode == ADDR_IMM && (val & 0x100)) { // Si le 9ème bit (bit de signe) vaut 1
        inst->operand = val - 512;
    } else {
        inst->operand = val;
    }

    return ERR_OK;
}

/*
 * Tests 
 */

void test_decode(uint16_t raw) {
    Instruction inst;
    ErrorCode err = decode_instruction(raw, &inst);

    printf("0x%04X -> ", raw);
    if (err == ERR_OK) {
        printf("OK | opcode=%d, mode=%d, operand=%d\n", inst.opcode, inst.mode, inst.operand);
    } else if (err == ERR_OPCODE) {
        printf("ERR_OPCODE\n");
    } else if (err == ERR_ADDR_MODE) {
        printf("ERR_ADDR_MODE\n");
    }
}

/*
 * Main
 */

int main(void) {
    test_decode(0x0280); // LDA 5    -> OK
    test_decode(0xFD80); // LDA -5   -> OK
    test_decode(0x04A2); // ADA &9   -> OK
    test_decode(0x0485); // STX 9    -> ERR_ADDR_MODE
    test_decode(0x02D8); // ??? *5   -> ERR_OPCODE
    return 0;
}
