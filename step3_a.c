#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

/*
 *
 * Définition des structures
 *
 */

// taille de la mémoire M2M (adresses 0 à 511)
#define MEM_SIZE 512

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

// code d'erreur (ERR_ADDRESS et ERR_OVERFLOW sont nouveaux)
typedef enum {
    ERR_OK = 0,
    ERR_OPCODE,
    ERR_ADDR_MODE,
    ERR_ADDRESS,
    ERR_OVERFLOW,
    ERR_PORT,
    ERR_INPUT
} ErrorCode;

// structure d'une instruction décodée
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;
} Instruction;

// la machine M2M : mémoire + registres
typedef struct {
    uint16_t mem[MEM_SIZE]; // mémoire
    uint16_t ir;            // registre d'instruction
    int16_t acc;            // accumulateur
    int16_t xr;             // registre d'index
    bool n;                 // flag N (négatif)
    bool z;                 // flag Z (zéro)
    uint16_t pc;            // program counter (0 à 511)
    bool stop;              // true quand STP a été exécuté
} Machine;

// modes d'adressages autorisés pour chaque opcode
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

// noms des instructions (pour l'affichage)
const char *MNEMONICS[NB_OPCODES] = {
    "LDA", "STA", "ADA", "SBA", "LDX",
    "STX", "ADX", "SBX", "CPA", "CPX", "BRI",
    "BZT", "BZF", "BNT", "BNF", "INP", "OUT", "STP"
};

/*
 *
 * Initialisation et affichage
 *
 */

// met la machine à zéro (PC = 0)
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
    m->stop = false;
}

// affiche l'état des registres
void print_state(const Machine *m) {
    printf("   PC=%3d IR=0x%04X ACC=%6d XR=%6d N=%d Z=%d\n",
           m->pc, m->ir, m->acc, m->xr, m->n, m->z);
}

// affiche un message pour chaque code d'erreur
void print_error(ErrorCode err) {
    switch (err) {
        case ERR_OK:        printf("OK\n"); break;
        case ERR_OPCODE:    printf("ERR_OPCODE : code operation inexistant\n"); break;
        case ERR_ADDR_MODE: printf("ERR_ADDR_MODE : mode d'adressage interdit\n"); break;
        case ERR_ADDRESS:   printf("ERR_ADDRESS : adresse hors memoire\n"); break;
        case ERR_OVERFLOW:  printf("ERR_OVERFLOW : valeur non representable sur 16 bits\n"); break;
        case ERR_PORT:      printf("ERR_PORT : port inexistant\n"); break;
        case ERR_INPUT:     printf("ERR_INPUT : lecture échouée\n"); break;

    }
}

/*
 *
 * Décodage (étape 1)
 *
 */

ErrorCode decode_instruction(uint16_t raw, Instruction *inst) {
    // Extraction des champs par masques et décalages binaires
    uint16_t op   = raw & 0x1F;          // Bits 0 à 4
    uint16_t mode = (raw >> 5) & 0x03;   // Bits 5 à 6
    uint16_t val  = (raw >> 7) & 0x1FF;  // Bits 7 à 15

    // Vérification du code opération
    if (op >= NB_OPCODES) {
        return ERR_OPCODE;
    }

    // Vérification du mode d'adressage pour cette opération
    if (!ALLOWED_MODES[op][mode]) {
        return ERR_ADDR_MODE;
    }

    inst->opcode = (Opcode)op;
    inst->mode   = (AddrMode)mode;

    // Signe sur 9 bits (uniquement en mode immédiat)
    if (mode == ADDR_IMM && (val & 0x100)) {
        inst->operand = (int16_t)(val - 512);
    } else {
        inst->operand = (int16_t)val;
    }

    return ERR_OK;
}

/*
 *
 * Résolution de l'opérande
 *
 */

// calcule l'adresse mémoire visée (modes direct, indirect, indexé)
// utilisée pour les lectures ET les écritures
ErrorCode resolve_address(const Machine *m, const Instruction *inst, uint16_t *addr) {
    int a;

    switch (inst->mode) {
        // M(Ofield)
        case ADDR_DIR: a = inst->operand; break;
        // M(M(Ofield))
        case ADDR_IND: a = m->mem[inst->operand]; break;
        // M(Ofield + XR)
        case ADDR_IDX: a = inst->operand + m->xr; break;
        // immédiat : pas d'adresse
        default: return ERR_ADDR_MODE;
    }

    // l'adresse doit être dans la mémoire
    if (a < 0 || a >= MEM_SIZE) {
        return ERR_ADDRESS;
    }
    *addr = (uint16_t)a;
    return ERR_OK;
}

// calcule la valeur de l'opérande pour une lecture
ErrorCode read_operand(const Machine *m, const Instruction *inst, int16_t *value) {
    uint16_t addr;

    // immédiat : la valeur est dans l'instruction
    if (inst->mode == ADDR_IMM) {
        *value = inst->operand;
        return ERR_OK;
    }

    // sinon : on lit la mémoire à l'adresse calculée
    ErrorCode err = resolve_address(m, inst, &addr);
    if (err != ERR_OK) {
        return err;
    }
    // mot lu interprété comme entier signé
    *value = (int16_t)m->mem[addr];
    return ERR_OK;
}

/*
 *
 * Codes conditions et arithmétique
 *
 */

// cas (a) et (c) : N et Z selon une valeur (ACC ou XR)
void set_flags_value(Machine *m, int16_t v) {
    m->n = (v < 0);
    m->z = (v == 0);
}

// cas (b) et (d) : N et Z selon la comparaison a / b
void set_flags_compare(Machine *m, int16_t a, int16_t b) {
    m->n = (a < b);
    m->z = (a == b);
}

// vérifie qu'un résultat tient sur 16 bits signés
ErrorCode check_overflow(int result, int16_t *out) {
    if (result > 32767 || result < -32768) {
        return ERR_OVERFLOW;
    }
    *out = (int16_t)result;
    return ERR_OK;
}

/*
 *
 * Exécution
 *
 */

// exécute un branchement (BRI, BZT, BZF, BNT, BNF)
ErrorCode execute_branch(Machine *m, const Instruction *inst) {
    bool jump = false;
    int16_t target;

    // condition de saut
    switch (inst->opcode) {
        case BRI: jump = true;   break;
        case BZT: jump = m->z;   break;
        case BZF: jump = !m->z;  break;
        case BNT: jump = m->n;   break;
        case BNF: jump = !m->n;  break;
        default: break;
    }

    if (!jump) {
        return ERR_OK;
    }

    // adresse de destination
    ErrorCode err = read_operand(m, inst, &target);
    if (err != ERR_OK) {
        return err;
    }
    if (inst->mode == ADDR_IMM) {
        // en immédiat, c'est une adresse (0 à 511), pas un signé
        target = inst->operand & 0x1FF;
    }
    if (target < 0 || target >= MEM_SIZE) {
        return ERR_ADDRESS;
    }
    m->pc = (uint16_t)target;
    return ERR_OK;
}

// exécute une instruction déjà décodée
ErrorCode execute_instruction(Machine *m, const Instruction *inst) {
    ErrorCode err;
    int16_t val = 0;
    uint16_t addr;

    switch (inst->opcode) {
        // chargements
        case LDA:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            m->acc = val;
            set_flags_value(m, m->acc);
            break;
        case LDX:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            m->xr = val;
            set_flags_value(m, m->xr);
            break;

        // stockages
        case STA:
            err = resolve_address(m, inst, &addr);
            if (err != ERR_OK) return err;
            m->mem[addr] = (uint16_t)m->acc;
            break;
        case STX:
            err = resolve_address(m, inst, &addr);
            if (err != ERR_OK) return err;
            m->mem[addr] = (uint16_t)m->xr;
            break;

        // additions et soustractions
        case ADA:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            err = check_overflow(m->acc + val, &m->acc);
            if (err != ERR_OK) return err;
            set_flags_value(m, m->acc);
            break;
        case SBA:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            err = check_overflow(m->acc - val, &m->acc);
            if (err != ERR_OK) return err;
            set_flags_value(m, m->acc);
            break;
        case ADX:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            err = check_overflow(m->xr + val, &m->xr);
            if (err != ERR_OK) return err;
            set_flags_value(m, m->xr);
            break;
        case SBX:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            err = check_overflow(m->xr - val, &m->xr);
            if (err != ERR_OK) return err;
            set_flags_value(m, m->xr);
            break;

        // comparaisons
        case CPA:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            set_flags_compare(m, m->acc, val);
            break;
        case CPX:
            err = read_operand(m, inst, &val);
            if (err != ERR_OK) return err;
            set_flags_compare(m, m->xr, val);
            break;

        // branchements
        case BRI: case BZT: case BZF: case BNT: case BNF:
            return execute_branch(m, inst);

        // INP, OUT, STP : fait à l'étape 3
        case INP: {
            int x;
            if (inst->operand != 0) return ERR_PORT;
            if(scanf("%d",&x) != 1) return ERR_INPUT;
            err = check_overflow(x, &m->acc);
            if (err != ERR_OK) return err;
            set_flags_value(m, m->acc);
            break;
        }           
        
        case OUT: 
            if (inst->operand != 0) return ERR_PORT;
            printf("%d\n",m->acc);
            break;

        case STP:
            m->acc = inst->operand;
            m->stop = true;
            break;

        default:
            break;
    }
    return ERR_OK;
}

void run(Machine *m){
    while(m->stop != true){
        ErrorCode err = step(m);
        if(err != ERR_OK){
            print_error(err);
            print_state(m);
            return;
        }
    }
    print_state(m);
}

// exécute une étape : lecture, décodage, incrément de PC, exécution
ErrorCode step(Machine *m) {
    Instruction inst;

    // PC doit pointer dans la mémoire
    if (m->pc >= MEM_SIZE) {
        return ERR_ADDRESS;
    }

    m->ir = m->mem[m->pc];                      // copie dans IR
    ErrorCode err = decode_instruction(m->ir, &inst);
    if (err != ERR_OK) {
        return err;
    }
    // PC avance avant l'exécution (utile pour les branchements)
    m->pc++;

    printf("   %s mode=%d operand=%d\n", MNEMONICS[inst.opcode], inst.mode, inst.operand);
    return execute_instruction(m, &inst);
}

/*
 *
 * Tests
 *
 */

// construit une instruction 16 bits (code | mode << 5 | opérande << 7)
#define INSTR(op, mode, val) ((uint16_t)((op) | ((mode) << 5) | (((val) & 0x1FF) << 7)))

// charge un programme, exécute nb_steps étapes (ou jusqu'à une erreur)
void run_test(const char *name, const uint16_t *prog, int len, int nb_steps, Machine *m) {
    printf("=== %s ===\n", name);
    init_machine(m);
    for (int i = 0; i < len; i++) {
        m->mem[i] = prog[i];
    }
    for (int i = 0; i < nb_steps; i++) {
        ErrorCode err = step(m);
        if (err != ERR_OK) {
            printf("   -> ");
            print_error(err);
            break;
        }
    }
    print_state(m);
}

int main(void) {
    Machine m;

    // 5 + 3 = 8 (exemple du sujet) : attendu mem[5] = 8
    uint16_t p1[] = {0x0280, 0x0182, 0x02A1, 0x0011};
    run_test("5 + 3", p1, 4, 3, &m);
    printf("   mem[5] = %d (attendu 8)\n\n", m.mem[5]);

    // adressages direct et indexé : attendu mem[50]=10, mem[55]=1, ACC=10, XR=10
    uint16_t p2[] = {
        INSTR(LDA, ADDR_IMM, 10), INSTR(STA, ADDR_DIR, 50),
        INSTR(LDX, ADDR_IMM, 5),  INSTR(LDA, ADDR_IMM, 1),
        INSTR(STA, ADDR_IDX, 50), INSTR(LDA, ADDR_DIR, 50),
        INSTR(ADX, ADDR_IMM, 5),  INSTR(STP, ADDR_IMM, 0)
    };
    run_test("Direct et indexe", p2, 8, 7, &m);
    printf("   mem[50]=%d (attendu 10), mem[55]=%d (attendu 1)\n\n", m.mem[50], m.mem[55]);

    Machine m;
    init_machine(&m);
    for (int i = 0; i < 8; i++) m.mem[i] = p2[i];
    run(&m);

    // adressage indirect : mem[4] = 6, mem[6] = 42 -> attendu ACC = 42
    uint16_t p3[] = {INSTR(LDA, ADDR_IND, 4), INSTR(STP, ADDR_IMM, 0), 0, 0, 6, 0, 42};
    run_test("Indirect", p3, 7, 1, &m);
    printf("\n");

    // codes conditions : -5 + 5 -> ACC = 0, Z = 1
    uint16_t p4[] = {INSTR(LDA, ADDR_IMM, -5), INSTR(ADA, ADDR_IMM, 5)};
    run_test("Flags N et Z", p4, 2, 2, &m);
    printf("\n");

    // branchement pris : 5 > 3 donc N=0, BNF saute -> ACC reste 5
    uint16_t p5[] = {
        INSTR(LDA, ADDR_IMM, 5), INSTR(CPA, ADDR_IMM, 3),
        INSTR(BNF, ADDR_IMM, 4), INSTR(LDA, ADDR_IMM, -1), INSTR(STP, ADDR_IMM, 0)
    };
    run_test("Branchement pris", p5, 5, 3, &m);
    printf("\n");

    // branchement non pris : BNT avec N=0 ne saute pas -> ACC = -1
    uint16_t p6[] = {
        INSTR(LDA, ADDR_IMM, 5), INSTR(CPA, ADDR_IMM, 3),
        INSTR(BNT, ADDR_IMM, 4), INSTR(LDA, ADDR_IMM, -1), INSTR(STP, ADDR_IMM, 0)
    };
    run_test("Branchement non pris", p6, 5, 4, &m);
    printf("\n");

    uint16_t p7[] = {
        INSTR(INP, ADDR_IMM, 0), INSTR(ADA, ADDR_IMM, 1), 
        INSTR(OUT, ADDR_IMM, 0)};
    run_test("INP OUT", p7, 3, 3, &m);

    // erreurs
    uint16_t e1[] = {0x02D8};
    run_test("Erreur OPCODE", e1, 1, 1, &m);
    printf("\n");

    uint16_t e2[] = {0x0485};
    run_test("Erreur ADDR_MODE", e2, 1, 1, &m);
    printf("\n");

    uint16_t e3[] = {INSTR(LDA, ADDR_IND, 2), INSTR(STP, ADDR_IMM, 0), 600};
    run_test("Erreur ADDRESS (indirect)", e3, 3, 1, &m);
    printf("\n");

    uint16_t e4[] = {INSTR(LDX, ADDR_IMM, 200), INSTR(LDA, ADDR_IDX, 400)};
    run_test("Erreur ADDRESS (indexe)", e4, 2, 2, &m);
    printf("\n");

    uint16_t e5[] = {INSTR(LDA, ADDR_DIR, 3), INSTR(ADA, ADDR_IMM, 1), INSTR(STP, ADDR_IMM, 0), 32767};
    run_test("Erreur OVERFLOW", e5, 4, 2, &m);

    return 0;
}
