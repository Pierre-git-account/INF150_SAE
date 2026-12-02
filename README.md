# Simulateur et assembleur du microprocesseur M2M

SAÉ FIP INF 150 - IMT Atlantique - Anaïs AUDOIN, Pierre MORVAN

Le projet est composé de deux programmes en C :
- un **simulateur** : il charge un fichier binaire dans la mémoire M2M et l'exécute (étapes 1 à 3) ;
- un **assembleur** : il lit un fichier texte `.m2m` et le traduit en binaire (étapes 4 à 7, en cours).

Les deux programmes sont indépendants : le simulateur exécute des fichiers `.bin`, l'assembleur lira des fichiers `.m2m`.

## Organisation

```
.
├── README.md
├── step1/step1.c            décodage d'une instruction
├── step2/step2.c            exécution d'une instruction
├── step3/step3.c            simulateur complet (fichier binaire, INP/OUT/STP)
│   └── *.bin                programmes de test
└── step4/step4.c            assembleur : analyse lexicale
    └── *.m2m                programmes de test
```

Chaque étape repart du code de la précédente. Les fichiers précédents sont conservés dans leur dossier.

Compilation et exécution :

```
gcc -Wall -Wextra -o step3 step3/step3.c
./step3 programme.bin          exécute un programme
./step3 programme.bin debug    affiche chaque instruction, les registres et la mémoire

gcc -Wall -Wextra -o step4 step4/step4.c
./step4 programme.m2m          analyse un fichier assembleur
```

---

## Step 1 - Décodage

### Structures de données

Une instruction M2M est un mot de 16 bits : code opération (bits 0 à 4), mode d'adressage (bits 5 et 6), opérande (bits 7 à 15). Le mot brut est lu dans un `uint16_t`. Une fois décodée, l'instruction est rangée dans une structure :

```c
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;   // signé, car l'opérande immédiat peut être négatif
} Instruction;
```

Les catalogues de codes sont des types énumérés : `Opcode` (18 instructions, de 0 à 17), `AddrMode` (de 0 à 3) et `ErrorCode` (`ERR_OK`, `ERR_OPCODE`, `ERR_ADDR_MODE`).

Les modes autorisés pour chaque instruction sont dans un tableau de booléens `ALLOWED_MODES[NB_OPCODES][4]`, indexé par l'opcode puis par le mode. Il est constant. Par exemple, STA et STX interdisent le mode immédiat, INP, OUT et STP n'autorisent que lui.

### Décodage

`decode_instruction(raw, &inst)` découpe le mot avec des masques et des décalages (`&` et `>>`), puis :
- retourne `ERR_OPCODE` si le code opération est supérieur ou égal à `NB_OPCODES` ;
- retourne `ERR_ADDR_MODE` si `ALLOWED_MODES` interdit ce mode pour cette instruction ;
- remplit la structure sinon.

En mode immédiat, l'opérande est un entier signé sur 9 bits : si le bit 8 vaut 1, on retire 512 (exemple : 507 devient -5).

### Tests

Les cinq mots du sujet : `0x0280` (LDA 5), `0xFD80` (LDA -5), `0x04A2` (ADA &9), `0x0485` (`ERR_ADDR_MODE`), `0x02D8` (`ERR_OPCODE`). Les résultats sont ceux attendus.

---

## Step 2 - Exécution d'une instruction

### Structures de données

Les registres et la mémoire sont regroupés dans une structure `Machine`, passée par pointeur aux fonctions :

| Champ | Type | Rôle |
|---|---|---|
| `mem[512]` | `uint16_t` | mémoire (`MEM_SIZE` = 512) |
| `ir` | `uint16_t` | mot de l'instruction en cours |
| `acc`, `xr` | `int16_t` | accumulateur et index (signés pour l'arithmétique) |
| `n`, `z` | `bool` | codes conditions |
| `pc` | `uint16_t` | compteur ordinal (0 à 511) |

Le registre SR n'est pas stocké sur 16 bits : N, Z et PC sont trois champs séparés, plus lisibles.

Deux codes d'erreur sont ajoutés : `ERR_ADDRESS` (adresse hors mémoire) et `ERR_OVERFLOW` (valeur non représentable sur 16 bits).

### Fonctions

| Fonction | Rôle |
|---|---|
| `init_machine` | met la mémoire et les registres à 0 |
| `resolve_address` | calcule l'adresse visée (direct, indirect, indexé) ; sert aux lectures et aux écritures |
| `read_operand` | donne la valeur de l'opérande (immédiat : valeur de l'instruction, sinon lecture en mémoire) |
| `update_flags` | met à jour N et Z d'après une valeur |
| `jump` | branchement : met l'adresse de destination dans PC |
| `execute_instruction` | un `switch` avec un `case` par instruction |
| `step` | exécute une étape : lecture dans IR, décodage, PC + 1, exécution |
| `print_state`, `print_error` | affichage des registres et des erreurs |

PC est incrémenté avant l'exécution : un branchement peut ainsi simplement le remplacer.

### Choix à noter

- En mode immédiat, l'opérande d'un branchement est une adresse (0 à 511) : on la lit avec `& 0x1FF` et non comme un signé. Sinon les adresses de 256 à 511 seraient vues comme négatives.
- L'exemple `branch.m2m` du sujet indique un saut avec BNT alors que N = 0. D'après le tableau des instructions, BNT saute si N = 1 : on a suivi le tableau.

### Tests

Programmes écrits en dur dans la mémoire : 5 + 3, adressages direct, indexé et indirect, branchement pris et non pris, et les erreurs `ERR_OPCODE`, `ERR_ADDR_MODE`, `ERR_ADDRESS` et `ERR_OVERFLOW`. Tous donnent le résultat attendu.

---

## Step 3 - Exécution d'un programme

### Évolutions

- **INP** : demande un nombre au clavier (`scanf`) et le met dans ACC. Une saisie invalide donne le nouveau code `ERR_INPUT`, une valeur de plus de 16 bits donne `ERR_OVERFLOW`.
- **OUT** : affiche ACC sous forme de nombre.
- Seul le port 0 (clavier et écran) est géré : le numéro de port de INP et OUT est ignoré.
- **STP** : charge son opérande (code de fin) dans ACC et met le champ `halted` de `Machine` à `true`.

### Boucle d'exécution

Pour signaler la fin du programme, on a ajouté le champ `halted` plutôt que de changer l'API de `step`. `run_program` répète `step` tant que `halted` est faux, et s'arrête à la première erreur. Un programme sans STP s'arrête sur `ERR_ADDRESS` en arrivant à l'adresse 512.

### Chargement d'un fichier

`load_program` lit le fichier avec `fread`, directement dans la mémoire, par mots de 16 bits. Elle refuse un fichier introuvable, vide ou de plus de 512 mots.

L'ordre des octets est celui de l'ordinateur (poids faible d'abord sur les PC courants). Un fichier écrit à la main avec `xxd` dans l'ordre inverse aura ses octets intervertis deux à deux.

### Affichage et débogage

- `print_instruction` affiche une instruction en assembleur (`STA &5`, `LDA *4`, `STA #50`).
- `print_memory` affiche les mots non nuls de la mémoire.
- Avec l'argument `debug`, on voit chaque instruction avant son exécution et les registres après, puis la mémoire à la fin.

En cas d'erreur, le programme affiche le message et l'état des registres.

### Tests

| Fichier | Programme | Résultat |
|---|---|---|
| `addition.bin` | LDA 5, ADA 3, OUT 0, STP 0 | affiche 8 |
| `countdown.bin` | boucle SBA / BZF | affiche 3, 2, 1 |
| `input.bin` | INP 0, OUT 0, STP 0 | affiche le nombre saisi |
| `error.bin` | LDA 5, code opération inexistant | `ERR_OPCODE` et registres |
| `stop7.bin` | STP 7 | code de fin 7 |
| `abs.bin` (fourni) | valeur absolue | -5 donne 5 |
| `output.bin` (fourni) | INP 30, ADA 3, OUT 0 | saisie 4, affiche 7 |
| `hello.bin` (fourni) | parcourt une liste de codes ASCII | affiche 72, 101, 108... |

`hello.bin` est prévu pour afficher du texte, mais OUT affiche des nombres : le programme s'exécute correctement, avec ses codes ASCII sous forme de nombres.

---

## Step 4 - Assembleur : analyse lexicale

Cette étape lit un fichier `.m2m` ligne par ligne et repère les mots de chaque ligne. Elle ne produit pas encore de binaire.

### Structures de données

```c
typedef struct {
    char label[MAX_LINE];
    char opcode[MAX_LINE];    // mnémonique ou directive
    char operand[MAX_LINE];
} AsmLine;
```

Un mot absent reste vide. Le code d'erreur `AsmError` contient `ASM_OK`, `ASM_IGNORED` (commentaire ou ligne vide), `ASM_ERR_LABEL`, `ASM_ERR_NO_OPCODE` et `ASM_ERR_NO_OPERAND`.

### Analyse d'une ligne

`parse_line` suit les règles de la spécification :
1. une ligne qui commence par `*` est un commentaire ;
2. une ligne vide est ignorée ;
3. si le premier caractère n'est pas un blanc, le premier mot est le label (1 à 4 caractères alphanumériques) ;
4. viennent ensuite l'instruction (ou la directive) puis l'opérande ;
5. le reste de la ligne est un commentaire.

Les fonctions `skip_blanks` (saute les espaces et tabulations) et `read_word` (copie un mot) sont utilisées pour avancer dans la ligne. `is_blank` et `is_alnum` sont écrites avec des comparaisons simples, sans `ctype.h`.

### Erreurs gérées

Fichier absent, label invalide (trop long ou avec un caractère non alphanumérique), pas d'instruction (label seul), pas d'opérande, ligne de plus de 255 caractères (taille du buffer, la ligne est sautée). Une erreur n'arrête pas l'analyse : chaque erreur est signalée avec son numéro de ligne, puis le nombre total est affiché.

### Choix à noter

- Une instruction sans opérande est une erreur : le sujet le demande à cette étape, et sans cela un opérande absent ne se distinguerait pas d'un début de commentaire.
- Les mots ne sont pas vérifiés : on ne contrôle pas encore que l'instruction est un vrai mnémonique ni que l'opérande est bien écrit (étape 5).

### Tests

- `addition.m2m`, `memory.m2m`, `branch.m2m` : exemples du sujet, analysés sans erreur.
- `errors.m2m` : label trop long, label avec un tiret, label seul, instruction sans opérande, tabulations, ligne vide. Les 4 erreurs sont détectées avec le bon numéro de ligne.

---

## Suite

- Step 5 : analyse syntaxique (mnémoniques, directives, modes d'adressage, opérandes).
- Step 6 : liste des instructions analysées et table des symboles.
- Step 7 : génération du fichier binaire, puis tests de bout en bout avec le simulateur.
