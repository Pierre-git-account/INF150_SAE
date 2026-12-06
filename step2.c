#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define MEM_SIZE 512   // taille de la mémoire

/*
 * Définition des structures
 */

// opcode
typedef enum {
    LDA, STA, ADA, SBA, LDX,
    STX, ADX, SBX, CPA, CPX, BRI,
    BZT, BZF, BNT, BNF, INP, OUT, STP,
    NB_OPCODES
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
    ERR_ADDR_MODE,
    ERR_ADDRESS,
    ERR_OVERFLOW
} ErrorCode;

// instruction décodée
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;
} Instruction;

// machine (mémoire et registres)
typedef struct {
    uint16_t mem[MEM_SIZE];
    uint16_t ir;
    int16_t acc;
    int16_t xr;
    bool n;
    bool z;
    uint16_t pc;
} Machine;

// modes d'adressage autorisés pour chaque opcode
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

/*
 * Initialisation de la machine
 */

// met la mémoire et les registres à 0
void init_machine(Machine *m) {
    for (int i = 0; i < MEM_SIZE; i++) {
        m->mem[i] = 0;
    }
    m->ir = 0;
    m->acc = 0;
    m->xr = 0;
    m->n = false;
    m->z = false;
    m->pc = 0;
}

// affiche les registres
void print_state(Machine *m) {
    printf("PC=%d IR=0x%X ACC=%d XR=%d N=%d Z=%d\n",
           m->pc, m->ir, m->acc, m->xr, m->n, m->z);
}

void print_error(ErrorCode err) {
    if (err == ERR_OPCODE) {
        printf("Erreur : code operation inexistant\n");
    } else if (err == ERR_ADDR_MODE) {
        printf("Erreur : mode d'adressage interdit\n");
    } else if (err == ERR_ADDRESS) {
        printf("Erreur : adresse en dehors de la memoire\n");
    } else if (err == ERR_OVERFLOW) {
        printf("Erreur : valeur trop grande pour 16 bits\n");
    }
}

/*
 * Accès aux données
 */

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

/*
 * Résolution de l'opérande
 */

// calcule l'adresse mémoire visée (direct, indirect, indexé)
// sert pour les lectures et pour les écritures
ErrorCode resolve_address(Machine *m, Instruction *inst, uint16_t *addr) {
    int a = 0;

    if (inst->mode == ADDR_DIR) {
        a = inst->operand;
    }
    if (inst->mode == ADDR_IND) {
        a = m->mem[inst->operand];
    }
    if (inst->mode == ADDR_IDX) {
        a = inst->operand + m->xr;
    }

    // l'adresse doit être entre 0 et 511
    if (a < 0 || a >= MEM_SIZE) {
        return ERR_ADDRESS;
    }
    *addr = a;
    return ERR_OK;
}

// donne la valeur de l'opérande (pour les lectures)
ErrorCode read_operand(Machine *m, Instruction *inst, int16_t *value) {
    uint16_t addr;
    ErrorCode err;

    if (inst->mode == ADDR_IMM) {
        *value = inst->operand;   // la valeur est dans l'instruction
        return ERR_OK;
    }

    err = resolve_address(m, inst, &addr);
    if (err != ERR_OK) {
        return err;
    }
    *value = m->mem[addr];   // on lit la mémoire
    return ERR_OK;
}

/*
 * Instructions
 */

// met à jour N et Z d'après une valeur (ACC ou XR)
void update_flags(Machine *m, int16_t value) {
    if (value < 0) {
        m->n = true;
    } else {
        m->n = false;
    }

    if (value == 0) {
        m->z = true;
    } else {
        m->z = false;
    }
}

// branchement : PC prend l'adresse de destination
ErrorCode jump(Machine *m, Instruction *inst) {
    int16_t target;
    ErrorCode err = read_operand(m, inst, &target);
    if (err != ERR_OK) {
        return err;
    }

    // en immédiat, c'est une adresse (0 à 511) et pas un signé
    if (inst->mode == ADDR_IMM) {
        target = inst->operand & 0x1FF;
    }

    if (target < 0 || target >= MEM_SIZE) {
        return ERR_ADDRESS;
    }
    m->pc = target;
    return ERR_OK;
}

// exécute une instruction déjà décodée
ErrorCode execute_instruction(Machine *m, Instruction *inst) {
    ErrorCode err;
    int16_t val;
    uint16_t addr;
    int result;

    switch (inst->opcode) {

    case LDA:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        m->acc = val;
        update_flags(m, m->acc);
        break;

    case STA:
        err = resolve_address(m, inst, &addr);
        if (err != ERR_OK) return err;
        m->mem[addr] = m->acc;
        break;

    case ADA:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        result = m->acc + val;
        if (result > 32767 || result < -32768) return ERR_OVERFLOW;
        m->acc = result;
        update_flags(m, m->acc);
        break;

    case SBA:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        result = m->acc - val;
        if (result > 32767 || result < -32768) return ERR_OVERFLOW;
        m->acc = result;
        update_flags(m, m->acc);
        break;

    case LDX:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        m->xr = val;
        update_flags(m, m->xr);
        break;

    case STX:
        err = resolve_address(m, inst, &addr);
        if (err != ERR_OK) return err;
        m->mem[addr] = m->xr;
        break;

    case ADX:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        result = m->xr + val;
        if (result > 32767 || result < -32768) return ERR_OVERFLOW;
        m->xr = result;
        update_flags(m, m->xr);
        break;

    case SBX:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        result = m->xr - val;
        if (result > 32767 || result < -32768) return ERR_OVERFLOW;
        m->xr = result;
        update_flags(m, m->xr);
        break;

    case CPA:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        if (m->acc < val) {
            m->n = true;
        } else {
            m->n = false;
        }
        if (m->acc == val) {
            m->z = true;
        } else {
            m->z = false;
        }
        break;

    case CPX:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        if (m->xr < val) {
            m->n = true;
        } else {
            m->n = false;
        }
        if (m->xr == val) {
            m->z = true;
        } else {
            m->z = false;
        }
        break;

    case BRI:
        return jump(m, inst);

    case BZT:
        if (m->z == true) return jump(m, inst);
        break;

    case BZF:
        if (m->z == false) return jump(m, inst);
        break;

    case BNT:
        if (m->n == true) return jump(m, inst);
        break;

    case BNF:
        if (m->n == false) return jump(m, inst);
        break;

    // INP, OUT, STP : étape 3, ne font rien pour l'instant
    case INP:
    case OUT:
    case STP:
        break;

    default:
        break;
    }
    return ERR_OK;
}

// exécute une étape : lire, décoder, avancer PC, exécuter
ErrorCode step(Machine *m) {
    Instruction inst;
    ErrorCode err;

    if (m->pc >= MEM_SIZE) {
        return ERR_ADDRESS;
    }

    m->ir = m->mem[m->pc];                    // 1. lecture
    err = decode_instruction(m->ir, &inst);   // 2. décodage
    if (err != ERR_OK) {
        return err;
    }
    m->pc = m->pc + 1;                        // 3. PC avance
    return execute_instruction(m, &inst);     // 4. exécution
}

/*
 * Tests
 */

// charge un programme en mémoire puis exécute nb_steps étapes
void run(Machine *m, uint16_t prog[], int len, int nb_steps) {
    ErrorCode err;

    init_machine(m);
    for (int i = 0; i < len; i++) {
        m->mem[i] = prog[i];
    }
    for (int i = 0; i < nb_steps; i++) {
        err = step(m);
        if (err != ERR_OK) {
            print_error(err);
            break;
        }
    }
    print_state(m);
}

int main(void) {
    Machine m;

    printf("Test 1 : 5 + 3 (attendu : mem[5] = 8)\n");
    uint16_t p1[] = {0x0280, 0x0182, 0x02A1, 0x0011};
    run(&m, p1, 4, 3);
    printf("mem[5] = %d\n\n", m.mem[5]);

    printf("Test 2 : direct et indexe (attendu : mem[50]=10, mem[55]=1)\n");
    uint16_t p2[] = {0x0500, 0x1921, 0x0284, 0x0080,   // LDA 10, STA &50, LDX 5, LDA 1
                     0x1961, 0x1920, 0x0286, 0x0011};  // STA #50, LDA &50, ADX 5, STP 0
    run(&m, p2, 8, 7);
    printf("mem[50] = %d, mem[55] = %d\n\n", m.mem[50], m.mem[55]);

    printf("Test 3 : indirect (attendu : ACC = 42)\n");
    uint16_t p3[] = {0x0240, 0x0011, 0, 0, 6, 0, 42};  // LDA *4 ; mem[4]=6 ; mem[6]=42
    run(&m, p3, 7, 1);
    printf("\n");

    printf("Test 4 : branchement pris (attendu : ACC = 5)\n");
    uint16_t p4[] = {0x0280, 0x0188, 0x020E, 0xFF80, 0x0011};  // LDA 5, CPA 3, BNF 4, LDA -1, STP 0
    run(&m, p4, 5, 3);
    printf("\n");

    printf("Test 5 : branchement non pris (attendu : ACC = -1)\n");
    uint16_t p5[] = {0x0280, 0x0188, 0x020D, 0xFF80, 0x0011};  // LDA 5, CPA 3, BNT 4, LDA -1, STP 0
    run(&m, p5, 5, 4);
    printf("\n");

    printf("Test 6 : code operation inexistant\n");
    uint16_t e1[] = {0x02D8};
    run(&m, e1, 1, 1);
    printf("\n");

    printf("Test 7 : mode d'adressage interdit\n");
    uint16_t e2[] = {0x0485};
    run(&m, e2, 1, 1);
    printf("\n");

    printf("Test 8 : adresse en dehors de la memoire\n");
    uint16_t e3[] = {0x6404, 0xC860};                  // LDX 200, LDA #400 (400+200 = 600)
    run(&m, e3, 2, 2);
    printf("\n");

    printf("Test 9 : depassement (32767 + 1)\n");
    uint16_t e4[] = {0x01A0, 0x0082, 0x0011, 32767};   // LDA &3, ADA 1, STP 0, 32767
    run(&m, e4, 4, 2);

    return 0;
}