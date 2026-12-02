#include <stdio.h>
#include <string.h>
#include <stdbool.h>

#define MAX_LINE 256   // taille du buffer : 255 caractères maximum par ligne
#define MAX_LABEL 4    // un label fait de 1 à 4 caractères

/*
 * Définition des structures
 */

// code d'erreur de l'analyse d'une ligne
typedef enum {
    ASM_OK = 0,
    ASM_IGNORED,         // ligne vide ou commentaire
    ASM_ERR_LABEL,
    ASM_ERR_NO_OPCODE,
    ASM_ERR_NO_OPERAND
} AsmError;

// les mots trouvés sur une ligne (vides s'ils n'existent pas)
typedef struct {
    char label[MAX_LINE];
    char opcode[MAX_LINE];    // mnémonique ou directive
    char operand[MAX_LINE];
} AsmLine;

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
 * Affichage
 */

void print_asm_error(AsmError err, int line_number) {
    printf("Ligne %d : erreur, ", line_number);
    if (err == ASM_ERR_LABEL) {
        printf("label invalide (1 a %d caracteres alphanumeriques)\n", MAX_LABEL);
    } else if (err == ASM_ERR_NO_OPCODE) {
        printf("pas d'instruction\n");
    } else if (err == ASM_ERR_NO_OPERAND) {
        printf("pas d'operande\n");
    }
}

/*
 * Programme principal : lit le fichier ligne par ligne
 */

int main(int argc, char *argv[]) {
    FILE *f;
    char line[MAX_LINE];
    AsmLine parsed;
    AsmError err;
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
            printf("Ligne %d : label=[%s] instruction=[%s] operande=[%s]\n",
                   line_number, parsed.label, parsed.opcode, parsed.operand);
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
