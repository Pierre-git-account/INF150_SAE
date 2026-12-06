#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#define MAX_LINE 256   // taille du buffer : 255 caractères maximum par ligne
#define MAX_LABEL 4    // un label fait de 1 à 4 caractères
#define MEM_SIZE 512   // taille de la mémoire M2M
#define MAX_SYMBOLS 512   // nombre maximum de symboles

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
    ADDR_IMM = 0, // Immédiat : 5
    ADDR_DIR = 1, // Direct   : &5
    ADDR_IND = 2, // Indirect : *5
    ADDR_IDX = 3  // Indexé   : #5
} AddrMode;

// directive
typedef enum {
    DIR_DAT, DIR_VAR, DIR_CON,
    NB_DIRECTIVES
} Directive;

// code d'erreur de l'analyse d'une ligne
typedef enum {
    ASM_OK = 0,
    ASM_IGNORED,         // ligne vide ou commentaire
    ASM_ERR_LABEL,
    ASM_ERR_NO_OPCODE,
    ASM_ERR_NO_OPERAND,
    ASM_ERR_UNKNOWN,     // ni mnémonique, ni directive
    ASM_ERR_ADDR_MODE,   // mode interdit pour cette instruction
    ASM_ERR_OPERAND,     // opérande mal écrite
    ASM_ERR_NO_LABEL,    // CON sans label
    ASM_ERR_START,       // le programme ne commence pas par une instruction
    ASM_ERR_DUPLICATE,   // label déjà défini
    ASM_ERR_TOO_MANY,    // trop de symboles
    ASM_ERR_TOO_BIG,     // le programme dépasse la mémoire
    ASM_ERR_UNKNOWN_LABEL,   // label utilisé mais jamais défini
    ASM_ERR_RANGE        // valeur trop grande ou trop petite
} AsmError;

// l'opérande est un nombre ou un label
typedef enum {
    OPERAND_NUMBER,
    OPERAND_LABEL
} OperandType;

// les mots trouvés sur une ligne (vides s'ils n'existent pas)
typedef struct {
    char label[MAX_LINE];
    char opcode[MAX_LINE];    // mnémonique ou directive
    char operand[MAX_LINE];
} AsmLine;

// une ligne après l'analyse syntaxique
typedef struct {
    bool is_directive;
    Opcode opcode;           // si c'est une instruction
    Directive directive;     // si c'est une directive
    AddrMode mode;           // si c'est une instruction
    OperandType operand_type;
    int value;               // si l'opérande est un nombre
    char name[MAX_LABEL + 1];   // si l'opérande est un label
} Statement;

// une entrée de l'arbre syntaxique abstrait (AST)
typedef struct {
    int address;           // adresse en mémoire
    int line_number;       // ligne dans le fichier source
    Statement statement;
} AstEntry;

// l'AST : un tableau rempli au fur et à mesure
typedef struct {
    AstEntry entries[MEM_SIZE];
    int count;
} Ast;

// un symbole : un label et sa valeur (adresse, ou valeur d'une constante CON)
typedef struct {
    char name[MAX_LABEL + 1];
    int value;
} Symbol;

// la table des symboles
typedef struct {
    Symbol symbols[MAX_SYMBOLS];
    int count;
} SymbolTable;

// noms des instructions
const char *MNEMONICS[NB_OPCODES] = {
    "LDA", "STA", "ADA", "SBA", "LDX",
    "STX", "ADX", "SBX", "CPA", "CPX", "BRI",
    "BZT", "BZF", "BNT", "BNF", "INP", "OUT", "STP"
};

// noms des directives
const char *DIRECTIVES[NB_DIRECTIVES] = {"DAT", "VAR", "CON"};

// noms des modes (pour l'affichage)
const char *MODE_NAMES[4] = {"immediat", "direct", "indirect", "indexe"};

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
 * Fonctions sur les caractères et les chaînes
 */

bool is_blank(char c) {
    if (c == ' ' || c == '\t') {
        return true;
    }
    return false;
}

bool is_alnum(char c) {
    if (c >= '0' && c <= '9') {
        return true;
    }
    if (c >= 'a' && c <= 'z') {
        return true;
    }
    if (c >= 'A' && c <= 'Z') {
        return true;
    }
    return false;
}

// un label : 1 à 4 caractères alphanumériques
bool is_valid_label(char *label) {
    int i = 0;

    while (label[i] != '\0') {
        if (!is_alnum(label[i])) {
            return false;
        }
        i++;
    }
    if (i < 1 || i > MAX_LABEL) {
        return false;
    }
    return true;
}

// un nombre : un '-' facultatif suivi d'au moins un chiffre
bool is_number(char *text) {
    int i = 0;

    if (text[0] == '-') {
        i = 1;
    }
    if (text[i] == '\0') {
        return false;
    }
    while (text[i] != '\0') {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        i++;
    }
    return true;
}

// remplace le retour à la ligne de fin par '\0'
void remove_newline(char *line) {
    int i = 0;

    while (line[i] != '\0') {
        if (line[i] == '\n' || line[i] == '\r') {
            line[i] = '\0';
            break;
        }
        i++;
    }
}

// avance l'indice i jusqu'au prochain caractère qui n'est pas un blanc
int skip_blanks(char *line, int i) {
    while (is_blank(line[i])) {
        i++;
    }
    return i;
}

// copie le mot qui commence à l'indice i dans dest
// retourne l'indice du caractère qui suit le mot
int read_word(char *line, int i, char *dest) {
    int n = 0;

    while (line[i] != '\0' && !is_blank(line[i])) {
        dest[n] = line[i];
        n++;
        i++;
    }
    dest[n] = '\0';
    return i;
}

/*
 * Analyse lexicale d'une ligne
 */

AsmError parse_line(char *line, AsmLine *out) {
    int i;

    out->label[0] = '\0';
    out->opcode[0] = '\0';
    out->operand[0] = '\0';

    remove_newline(line);

    // ligne de commentaire
    if (line[0] == '*') {
        return ASM_IGNORED;
    }

    // ligne vide
    i = skip_blanks(line, 0);
    if (line[i] == '\0') {
        return ASM_IGNORED;
    }

    // label : seulement si le premier caractère n'est pas un blanc
    if (!is_blank(line[0])) {
        i = read_word(line, 0, out->label);
        if (!is_valid_label(out->label)) {
            return ASM_ERR_LABEL;
        }
    }

    // instruction ou directive
    i = skip_blanks(line, i);
    if (line[i] == '\0') {
        return ASM_ERR_NO_OPCODE;
    }
    i = read_word(line, i, out->opcode);

    // opérande
    i = skip_blanks(line, i);
    if (line[i] == '\0') {
        return ASM_ERR_NO_OPERAND;
    }
    read_word(line, i, out->operand);

    // la suite de la ligne est un commentaire, on l'ignore
    return ASM_OK;
}

/*
 * Analyse syntaxique d'une ligne
 */

// analyse l'opérande d'une instruction : mode, puis nombre ou label
AsmError analyse_operand(AsmLine *raw, Statement *st) {
    int start = 0;
    char *symbol;

    // le premier caractère donne le mode d'adressage
    st->mode = ADDR_IMM;
    if (raw->operand[0] == '&') {
        st->mode = ADDR_DIR;
        start = 1;
    }
    if (raw->operand[0] == '*') {
        st->mode = ADDR_IND;
        start = 1;
    }
    if (raw->operand[0] == '#') {
        st->mode = ADDR_IDX;
        start = 1;
    }

    // le symbole est ce qui suit le caractère de mode
    symbol = &raw->operand[start];
    if (symbol[0] == '\0') {
        return ASM_ERR_OPERAND;
    }

    if (is_number(symbol)) {
        // le signe '-' n'existe qu'en mode immédiat
        if (st->mode != ADDR_IMM && symbol[0] == '-') {
            return ASM_ERR_OPERAND;
        }
        st->operand_type = OPERAND_NUMBER;
        st->value = atoi(symbol);
    } else if (is_valid_label(symbol)) {
        st->operand_type = OPERAND_LABEL;
        strcpy(st->name, symbol);
    } else {
        return ASM_ERR_OPERAND;
    }
    return ASM_OK;
}

// vérifie qu'une ligne est une instruction ou une directive correcte
AsmError analyse_line(AsmLine *raw, Statement *st) {
    AsmError err;

    // est-ce un mnémonique ?
    for (int i = 0; i < NB_OPCODES; i++) {
        if (strcmp(raw->opcode, MNEMONICS[i]) == 0) {
            st->is_directive = false;
            st->opcode = i;
            err = analyse_operand(raw, st);
            if (err != ASM_OK) {
                return err;
            }
            if (!ALLOWED_MODES[st->opcode][st->mode]) {
                return ASM_ERR_ADDR_MODE;
            }
            return ASM_OK;
        }
    }

    // est-ce une directive ?
    for (int i = 0; i < NB_DIRECTIVES; i++) {
        if (strcmp(raw->opcode, DIRECTIVES[i]) == 0) {
            st->is_directive = true;
            st->directive = i;

            // CON a besoin d'un label
            if (st->directive == DIR_CON && raw->label[0] == '\0') {
                return ASM_ERR_NO_LABEL;
            }
            // l'opérande d'une directive est un nombre
            if (!is_number(raw->operand)) {
                return ASM_ERR_OPERAND;
            }
            st->operand_type = OPERAND_NUMBER;
            st->value = atoi(raw->operand);
            return ASM_OK;
        }
    }

    return ASM_ERR_UNKNOWN;
}

/*
 * Table des symboles et AST
 */

// cherche un label dans la table : retourne son indice, ou -1 s'il n'y est pas
int find_symbol(SymbolTable *table, char *name) {
    for (int i = 0; i < table->count; i++) {
        if (strcmp(table->symbols[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

// ajoute un label dans la table
AsmError add_symbol(SymbolTable *table, char *name, int value) {
    if (find_symbol(table, name) != -1) {
        return ASM_ERR_DUPLICATE;
    }
    if (table->count >= MAX_SYMBOLS) {
        return ASM_ERR_TOO_MANY;
    }
    strcpy(table->symbols[table->count].name, name);
    table->symbols[table->count].value = value;
    table->count++;
    return ASM_OK;
}

// ajoute une ligne analysée dans l'AST
AsmError add_entry(Ast *ast, int address, int line_number, Statement *st) {
    if (ast->count >= MEM_SIZE) {
        return ASM_ERR_TOO_BIG;
    }
    ast->entries[ast->count].address = address;
    ast->entries[ast->count].line_number = line_number;
    ast->entries[ast->count].statement = *st;
    ast->count++;
    return ASM_OK;
}

// enregistre une ligne analysée : label dans la table, ligne dans l'AST,
// puis avance le compteur d'adresse
AsmError record_line(Ast *ast, SymbolTable *table, AsmLine *raw,
                     Statement *st, int *address, int line_number) {
    AsmError err;
    int size;           // nombre de mots occupés en mémoire
    int symbol_value;

    // CON : pas de mot en mémoire, le label vaut la constante
    // DAT : réserve plusieurs mots
    // les autres : un mot
    size = 1;
    symbol_value = *address;
    if (st->is_directive && st->directive == DIR_CON) {
        size = 0;
        symbol_value = st->value;
    }
    if (st->is_directive && st->directive == DIR_DAT) {
        if (st->value < 1) {
            return ASM_ERR_OPERAND;
        }
        size = st->value;
    }

    // le programme doit tenir dans la mémoire
    if (*address + size > MEM_SIZE) {
        return ASM_ERR_TOO_BIG;
    }

    // label de la ligne
    if (raw->label[0] != '\0') {
        err = add_symbol(table, raw->label, symbol_value);
        if (err != ASM_OK) {
            return err;
        }
    }

    // CON n'a pas d'entrée dans l'AST
    if (size > 0) {
        err = add_entry(ast, *address, line_number, st);
        if (err != ASM_OK) {
            return err;
        }
    }

    *address = *address + size;
    return ASM_OK;
}

/*
 * Affichage
 */

// affiche ce qui a été reconnu sur une ligne
void print_statement(Statement *st) {    if (st->is_directive) {
        printf("directive %s, ", DIRECTIVES[st->directive]);
    } else {
        printf("instruction %s, mode %s, ", MNEMONICS[st->opcode], MODE_NAMES[st->mode]);
    }
    if (st->operand_type == OPERAND_NUMBER) {
        printf("nombre %d\n", st->value);
    } else {
        printf("label %s\n", st->name);
    }
}


// affiche l'AST
void print_ast(Ast *ast) {
    printf("AST :\n");
    for (int i = 0; i < ast->count; i++) {
        printf("  adresse %3d (ligne %d) : ", ast->entries[i].address,
               ast->entries[i].line_number);
        print_statement(&ast->entries[i].statement);
    }
}

// affiche la table des symboles
void print_symbols(SymbolTable *table) {
    printf("Table des symboles :\n");
    for (int i = 0; i < table->count; i++) {
        printf("  %s = %d\n", table->symbols[i].name, table->symbols[i].value);
    }
}

void print_asm_error(AsmError err, int line_number) {
    printf("Ligne %d : erreur, ", line_number);
    if (err == ASM_ERR_LABEL) {
        printf("label invalide (1 a %d caracteres alphanumeriques)\n", MAX_LABEL);
    } else if (err == ASM_ERR_NO_OPCODE) {
        printf("pas d'instruction\n");
    } else if (err == ASM_ERR_NO_OPERAND) {
        printf("pas d'operande\n");
    } else if (err == ASM_ERR_UNKNOWN) {
        printf("ni instruction, ni directive\n");
    } else if (err == ASM_ERR_ADDR_MODE) {
        printf("mode d'adressage interdit pour cette instruction\n");
    } else if (err == ASM_ERR_OPERAND) {
        printf("operande incorrecte\n");
    } else if (err == ASM_ERR_NO_LABEL) {
        printf("la directive CON demande un label\n");
    } else if (err == ASM_ERR_START) {
        printf("le programme doit commencer par une instruction\n");
    } else if (err == ASM_ERR_DUPLICATE) {
        printf("label deja defini\n");
    } else if (err == ASM_ERR_TOO_MANY) {
        printf("trop de labels (%d maximum)\n", MAX_SYMBOLS);
    } else if (err == ASM_ERR_TOO_BIG) {
        printf("le programme depasse la memoire (%d mots)\n", MEM_SIZE);
    } else if (err == ASM_ERR_UNKNOWN_LABEL) {
        printf("label inconnu\n");
    } else if (err == ASM_ERR_RANGE) {
        printf("valeur hors limites\n");
    }
}

/*
 * Seconde passe : génération du binaire
 */

// construit une instruction sur 16 bits : code | mode << 5 | opérande << 7
uint16_t encode_instruction(Opcode opcode, AddrMode mode, int operand) {
    uint16_t word;

    word = opcode;
    word = word | (mode << 5);
    word = word | ((operand & 0x1FF) << 7);   // 9 bits (complément à deux si négatif)
    return word;
}

// vérifie que la valeur tient dans le champ opérande de 9 bits
bool operand_fits(Statement *st, int value) {
    // direct, indirect, indexé : c'est une adresse
    if (st->mode != ADDR_IMM) {
        if (value >= 0 && value < MEM_SIZE) {
            return true;
        }
        return false;
    }

    // immédiat avec un branchement : c'est aussi une adresse
    if (st->opcode >= BRI && st->opcode <= BNF) {
        if (value >= 0 && value < MEM_SIZE) {
            return true;
        }
        return false;
    }

    // immédiat : entier signé sur 9 bits
    if (value >= -256 && value <= 255) {
        return true;
    }
    return false;
}

// calcule le mot de 16 bits d'une entrée de l'AST
AsmError encode_entry(AstEntry *entry, SymbolTable *table, uint16_t *word) {
    Statement *st = &entry->statement;
    int value;
    int index;

    // valeur de l'opérande : le nombre, ou la valeur du label
    if (st->operand_type == OPERAND_NUMBER) {
        value = st->value;
    } else {
        index = find_symbol(table, st->name);
        if (index == -1) {
            return ASM_ERR_UNKNOWN_LABEL;
        }
        value = table->symbols[index].value;
    }

    // VAR : le mot est la valeur elle-même (16 bits signés)
    if (st->is_directive) {
        if (value < -32768 || value > 32767) {
            return ASM_ERR_RANGE;
        }
        *word = value;
        return ASM_OK;
    }

    if (!operand_fits(st, value)) {
        return ASM_ERR_RANGE;
    }
    *word = encode_instruction(st->opcode, st->mode, value);
    return ASM_OK;
}

// parcourt l'AST et remplit la mémoire, retourne le nombre d'erreurs
int second_pass(Ast *ast, SymbolTable *table, uint16_t memory[], bool debug) {
    AsmError err;
    uint16_t word;
    int nb_errors = 0;

    for (int i = 0; i < ast->count; i++) {
        AstEntry *entry = &ast->entries[i];

        // DAT : les mots réservés restent à 0
        if (entry->statement.is_directive && entry->statement.directive == DIR_DAT) {
            continue;
        }

        err = encode_entry(entry, table, &word);
        if (err != ASM_OK) {
            print_asm_error(err, entry->line_number);
            nb_errors++;
        } else {
            memory[entry->address] = word;
            if (debug == true) {
                printf("  adresse %3d : 0x%04X\n", entry->address, word);
            }
        }
    }
    return nb_errors;
}

// écrit les nb_words premiers mots dans un fichier binaire
bool write_binary(char *filename, uint16_t memory[], int nb_words) {
    FILE *f = fopen(filename, "wb");

    if (f == NULL) {
        printf("Erreur : impossible de creer %s\n", filename);
        return false;
    }
    // écriture directe des mots (octets dans l'ordre de l'ordinateur,
    // comme pour la lecture du simulateur)
    fwrite(memory, sizeof(uint16_t), nb_words, f);
    fclose(f);
    return true;
}

/*
 * Programme principal : lit le fichier ligne par ligne
 */

int main(int argc, char *argv[]) {
    FILE *f;
    char line[MAX_LINE];
    AsmLine parsed;
    Statement statement;
    Ast ast;
    SymbolTable table;
    uint16_t memory[MEM_SIZE];
    bool debug = false;
    AsmError err;
    bool first_statement = true;
    int address = 0;   // adresse de la prochaine instruction ou donnée
    int line_number = 0;
    int nb_errors = 0;
    int c;

    ast.count = 0;
    table.count = 0;

    for (int i = 0; i < MEM_SIZE; i++) {
        memory[i] = 0;
    }

    if (argc < 3) {
        printf("Usage : %s fichier.m2m sortie.bin [debug]\n", argv[0]);
        return 1;
    }
    if (argc >= 4 && strcmp(argv[3], "debug") == 0) {
        debug = true;
    }

    f = fopen(argv[1], "r");
    if (f == NULL) {
        printf("Erreur : impossible d'ouvrir %s\n", argv[1]);
        return 1;
    }

    while (fgets(line, MAX_LINE, f) != NULL) {
        line_number++;

        // ligne trop longue : le buffer est plein sans retour à la ligne
        if (strlen(line) == MAX_LINE - 1 && line[MAX_LINE - 2] != '\n') {
            printf("Ligne %d : erreur, ligne de plus de %d caracteres\n",
                   line_number, MAX_LINE - 1);
            nb_errors++;
            // on saute la fin de cette ligne
            c = fgetc(f);
            while (c != '\n' && c != EOF) {
                c = fgetc(f);
            }
            continue;
        }

        err = parse_line(line, &parsed);
        if (err == ASM_OK) {
            err = analyse_line(&parsed, &statement);
        }

        // le programme doit commencer par une instruction
        if (err != ASM_IGNORED) {
            if (first_statement == true && err == ASM_OK && statement.is_directive) {
                err = ASM_ERR_START;
            }
            first_statement = false;
        }

        // enregistre la ligne dans l'AST et la table des symboles
        if (err == ASM_OK) {
            err = record_line(&ast, &table, &parsed, &statement, &address, line_number);
        }

        if (err != ASM_OK && err != ASM_IGNORED) {
            print_asm_error(err, line_number);
            nb_errors++;
        }
    }
    fclose(f);

    if (debug == true) {
        print_ast(&ast);
        print_symbols(&table);
    }

    // première passe avec erreurs : pas de binaire
    if (nb_errors > 0) {
        printf("Assemblage impossible : %d erreur(s)\n", nb_errors);
        return 1;
    }
    if (address == 0) {
        printf("Erreur : programme vide\n");
        return 1;
    }

    // seconde passe
    if (debug == true) {
        printf("Mots produits :\n");
    }
    nb_errors = second_pass(&ast, &table, memory, debug);
    if (nb_errors > 0) {
        printf("Assemblage impossible : %d erreur(s)\n", nb_errors);
        return 1;
    }

    if (write_binary(argv[2], memory, address) == false) {
        return 1;
    }
    printf("Assemblage termine : %s ecrit (%d mots)\n", argv[2], address);
    return 0;
}
