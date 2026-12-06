#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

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
    ERR_OVERFLOW,
    ERR_INPUT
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
    bool halted;   // vrai quand le programme est terminé (STP)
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

// noms des instructions (pour l'affichage)
const char *MNEMONICS[NB_OPCODES] = {
    "LDA", "STA", "ADA", "SBA", "LDX",
    "STX", "ADX", "SBX", "CPA", "CPX", "BRI",
    "BZT", "BZF", "BNT", "BNF", "INP", "OUT", "STP"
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
    m->halted = false;
}

// affiche les registres
void print_state(Machine *m) {
    printf("PC=%d IR=0x%X ACC=%d XR=%d N=%d Z=%d\n",
           m->pc, m->ir, m->acc, m->xr, m->n, m->z);
}

// affiche une instruction sous forme d'assembleur (ex : STA &5)
void print_instruction(Instruction *inst) {
    printf("%s ", MNEMONICS[inst->opcode]);
    if (inst->mode == ADDR_DIR) {
        printf("&");
    }
    if (inst->mode == ADDR_IND) {
        printf("*");
    }
    if (inst->mode == ADDR_IDX) {
        printf("#");
    }
    printf("%d\n", inst->operand);
}

// affiche les mots de la mémoire qui ne sont pas nuls
void print_memory(Machine *m) {
    for (int i = 0; i < MEM_SIZE; i++) {
        if (m->mem[i] != 0) {
            printf("mem[%d] = %d\n", i, m->mem[i]);
        }
    }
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
    } else if (err == ERR_INPUT) {
        printf("Erreur : saisie invalide\n");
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
    int number;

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

    // seul le port 0 (clavier) est géré
    case INP:
        printf("Saisir un nombre : ");
        if (scanf("%d", &number) != 1) return ERR_INPUT;
        if (number > 32767 || number < -32768) return ERR_OVERFLOW;
        m->acc = number;
        update_flags(m, m->acc);
        break;

    // seul le port 0 (écran) est géré
    case OUT:
        printf("Sortie : %d\n", m->acc);
        break;

    // l'opérande est le code de fin, chargé dans ACC
    case STP:
        err = read_operand(m, inst, &val);
        if (err != ERR_OK) return err;
        m->acc = val;
        m->halted = true;
        break;

    default:
        break;
    }
    return ERR_OK;
}

// exécute une étape : lire, décoder, avancer PC, exécuter
ErrorCode step(Machine *m, bool debug) {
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

    if (debug == true) {
        printf("Adresse %d : ", m->pc);
        print_instruction(&inst);
    }

    m->pc = m->pc + 1;                        // 3. PC avance
    return execute_instruction(m, &inst);     // 4. exécution
}

/*
 * Chargement et exécution du programme
 */

// charge un fichier binaire dans la mémoire
bool load_program(Machine *m, char *filename) {
    FILE *f = fopen(filename, "rb");
    int nb_words;

    if (f == NULL) {
        printf("Erreur : impossible d'ouvrir %s\n", filename);
        return false;
    }

    // lecture directe des mots de 16 bits (octets dans l'ordre de l'ordinateur)
    nb_words = fread(m->mem, sizeof(uint16_t), MEM_SIZE, f);

    // s'il reste des données, le fichier est trop grand
    if (nb_words == MEM_SIZE && fgetc(f) != EOF) {
        printf("Erreur : programme de plus de %d mots\n", MEM_SIZE);
        fclose(f);
        return false;
    }
    fclose(f);

    if (nb_words == 0) {
        printf("Erreur : fichier vide\n");
        return false;
    }
    return true;
}

// exécute les instructions jusqu'à STP ou jusqu'à une erreur
ErrorCode run_program(Machine *m, bool debug) {
    ErrorCode err;

    while (m->halted == false) {
        err = step(m, debug);
        if (err != ERR_OK) {
            return err;
        }
        if (debug == true) {
            print_state(m);
        }
    }
    return ERR_OK;
}

int main(int argc, char *argv[]) {
    Machine m;
    ErrorCode err;
    bool debug = false;

    if (argc < 2) {
        printf("Usage : %s fichier.bin [debug]\n", argv[0]);
        return 1;
    }
    if (argc >= 3 && strcmp(argv[2], "debug") == 0) {
        debug = true;
    }

    init_machine(&m);
    if (load_program(&m, argv[1]) == false) {
        return 1;
    }

    err = run_program(&m, debug);
    if (err == ERR_OK) {
        printf("Programme termine (code de fin : %d)\n", m.acc);
    } else {
        print_error(err);
        print_state(&m);
    }

    if (debug == true) {
        print_memory(&m);
    }

    if (err != ERR_OK) {
        return 1;
    }
    return 0;
}
