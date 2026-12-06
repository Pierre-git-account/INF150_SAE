#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#define MAX_LINE 256   // taille du buffer : 255 caractères maximum par ligne
#define MAX_LABEL 4    // un label fait de 1 à 4 caractères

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
    ASM_ERR_START        // le programme ne commence pas par une instruction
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
    char name[MAX_LINE];     // si l'opérande est un label
} Statement;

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
 * Affichage
 */

// affiche ce qui a été reconnu sur une ligne
void print_statement(AsmLine *raw, Statement *st) {
    printf("label=[%s] ", raw->label);
    if (st->is_directive) {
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
    }
}

/*
 * Programme principal : lit le fichier ligne par ligne
 */

int main(int argc, char *argv[]) {
    FILE *f;
    char line[MAX_LINE];
    AsmLine parsed;
    Statement statement;
    AsmError err;
    bool first_statement = true;
    int line_number = 0;
    int nb_errors = 0;
    int c;

    if (argc < 2) {
        printf("Usage : %s fichier.m2m\n", argv[0]);
        return 1;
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

        if (err == ASM_OK) {
            printf("Ligne %d : ", line_number);
            print_statement(&parsed, &statement);
        } else if (err == ASM_IGNORED) {
            printf("Ligne %d : commentaire ou ligne vide\n", line_number);
        } else {
            print_asm_error(err, line_number);
            nb_errors++;
        }
    }
    fclose(f);

    if (nb_errors == 0) {
        printf("Analyse terminee : %d lignes, aucune erreur\n", line_number);
        return 0;
    }
    printf("Analyse terminee : %d erreur(s)\n", nb_errors);
    return 1;
}
