/*
 * Éléments communs au simulateur et à l'assembleur M2M :
 * catalogues de codes, instruction décodée, codage et décodage.
 */

#ifndef M2M_H
#define M2M_H

#include <stdint.h>
#include <stdbool.h>

#define MEM_SIZE 512   // taille de la mémoire M2M (adresses 0 à 511)

// opcode
typedef enum {
    LDA, STA, ADA, SBA, LDX,
    STX, ADX, SBX, CPA, CPX, BRI,
    BZT, BZF, BNT, BNF, INP, OUT, STP,
    NB_OPCODES
} Opcode;

// mode d'adressage
typedef enum {
    ADDR_IMM = 0, // Immédiat (00) : 5
    ADDR_DIR = 1, // Direct   (01) : &5
    ADDR_IND = 2, // Indirect (10) : *5
    ADDR_IDX = 3  // Indexé   (11) : #5
} AddrMode;

// code d'erreur (déroutements)
typedef enum {
    ERR_OK = 0,
    ERR_OPCODE,
    ERR_ADDR_MODE,
    ERR_ADDRESS,
    ERR_OVERFLOW,
    ERR_INPUT
} ErrorCode;

// instruction décodée
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;
} Instruction;

// noms des instructions
extern const char *MNEMONICS[NB_OPCODES];

// modes d'adressage autorisés pour chaque opcode
extern const bool ALLOWED_MODES[NB_OPCODES][4];

// mot de 16 bits -> instruction (vérifie le code opération et le mode)
ErrorCode decode_instruction(uint16_t raw, Instruction *inst);

// instruction -> mot de 16 bits (l'opération inverse)
uint16_t encode_instruction(Instruction *inst);

#endif
