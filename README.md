# Simulateur et assembleur du microprocesseur M2M

SAÉ FIP INF 150 - IMT Atlantique - Anaïs AUDOIN, Pierre MORVAN

//
qu'est ce que c'est le projet
nom des auteurs/trcies
instruction sur comment installer/compiler/intégrere si c'est bibliotheque
comment exécuter
mettre si ya des choses originales
si ya des bugs identifiés
ou on s'est arreté
compte rendu, pk quels choix
//

## But du projet

Le M2M (Microprocessor 2 Modules) est un microprocesseur pédagogique : mémoire de 512 mots de 16 bits, 4 registres, 18 instructions et 4 modes d'adressage. Le projet réalise, en C, deux programmes :

- un simulateur : il charge un fichier binaire dans la mémoire M2M et l'exécute ;
- un assembleur : il lit un programme écrit en assembleur M2M (fichier `.m2m`) et produit le fichier binaire.

Le projet a été construit étape par étape, en suivant les steps proposées dans le sujet. Chaque étape est conservée dans son propre fichier `stepN.c`, la version finale est dans `step8_final_code/`.

## Avancement

- Steps 1 à 8 : réalisées. Le simulateur et l'assembleur sont fonctionnels et s'enchaînent : un programme `.m2m` assemblé s'exécute dans le simulateur.
- Step 9 (routines en M2M) et step 10 (extensions facultatives) : non réalisées.

## Arborescence

```
.
├── INF150 - Sujet SAE.pdf
├── README.md
├── Makefile                 compile tout le projet
├── step1.c                  décodage d'une instruction
├── step2.c                  exécution d'une instruction
├── step3.c                  simulateur complet
├── step4.c                  assembleur : analyse lexicale
├── step5.c                  assembleur : analyse syntaxique
├── step6.c                  assembleur : AST et table des symboles
├── step7.c                  assembleur : génération du binaire
├── step8_final_code/        version finale (code commun mis en commun)
│   ├── m2m.h
│   ├── m2m.c
│   ├── simulator.c
│   └── assembler.c
└── tests_files/             fichiers de test de toutes les étapes
    ├── step3_addition.bin
    ├── step3_input.bin
    ├── step3_error.bin
    ├── step4_valid.m2m
    ├── step4_lexicalerror.m2m
    ├── step5_valid.m2m
    ├── step5_syntaxerror.m2m
    ├── step6_symbolerror.m2m
    ├── step7_hello.m2m
    ├── step7_hello.bin
    └── step7_rangeerror.m2m
```

Les fichiers de test portent le nom de l'étape où ils servent. Les steps 1 et 2 n'ont pas de fichier : leurs tests sont écrits dans le `main` du programme. Les fichiers `.m2m` valides restent utilisables par toutes les étapes suivantes.

## Commandes importantes

Compilation de tout le projet (`step1` à `step7`, `simulator` et `assembler`) :

```
make
make clean
```

Une étape au choix :

```
./step1
./step2
./step3 tests_files/step3_addition.bin
./step3 tests_files/step3_addition.bin debug
./step4 tests_files/step4_valid.m2m
./step5 tests_files/step5_valid.m2m
./step6 tests_files/step5_valid.m2m
./step7 tests_files/step7_hello.m2m hello.bin
```

Version finale :

```
./assembler tests_files/step7_hello.m2m hello.bin
./assembler tests_files/step7_hello.m2m hello.bin debug
./simulator hello.bin
./simulator hello.bin debug
```

Comparer un binaire produit avec une référence (aucun affichage si les fichiers sont identiques) :

```
cmp hello.bin tests_files/step7_hello.bin
```

## Ce que fait chaque étape

- Step 1 : décoder un mot de 16 bits en instruction (code opération, mode, opérande) et vérifier qu'elle est valide.
- Step 2 : exécuter une instruction sur une machine (mémoire et registres).
- Step 3 : exécuter un programme complet chargé depuis un fichier binaire (entrées/sorties, arrêt, mode debug).
- Step 4 : lire un fichier assembleur ligne par ligne et repérer label, instruction et opérande.
- Step 5 : vérifier la syntaxe (mnémoniques, directives, modes d'adressage, opérandes).
- Step 6 : mémoriser le programme (AST avec adresses) et les labels (table des symboles).
- Step 7 : seconde passe, remplacer les labels par leur valeur, encoder et écrire le binaire.
- Step 8 : mettre en commun le code partagé par le simulateur et l'assembleur, et ranger le projet.

## Développement de chaque étape

### Step 1 - Décodage

Une instruction M2M est un mot de 16 bits : code opération (bits 0 à 4), mode d'adressage (bits 5 et 6), opérande (bits 7 à 15). Le mot brut est lu dans un `uint16_t`. Une fois décodée, l'instruction est rangée dans une structure :

```c
typedef struct {
    Opcode opcode;
    AddrMode mode;
    int16_t operand;   // signé, car l'opérande immédiat peut être négatif
} Instruction;
```

Les catalogues de codes sont des types énumérés : `Opcode` (18 instructions), `AddrMode` (4 modes) et `ErrorCode`. Les modes autorisés pour chaque instruction sont dans un tableau de booléens constant `ALLOWED_MODES[NB_OPCODES][4]`, indexé par l'opcode puis par le mode.

`decode_instruction` découpe le mot avec des masques et des décalages (`&` et `>>`), retourne `ERR_OPCODE` si le code opération n'existe pas, `ERR_ADDR_MODE` si le mode est interdit, et remplit la structure sinon. En mode immédiat, l'opérande est un entier signé sur 9 bits : si le bit 8 vaut 1, on retire 512 (507 devient -5).

Tests : les cinq mots du sujet sont dans le `main` (`0x0280`, `0xFD80`, `0x04A2`, `0x0485`, `0x02D8`). Les résultats sont ceux attendus.

### Step 2 - Exécution d'une instruction

La mémoire et les registres sont regroupés dans une structure `Machine`, passée par pointeur aux fonctions :

- `mem[512]` : la mémoire (`MEM_SIZE`) ;
- `ir` : le mot de l'instruction en cours ;
- `acc` et `xr` : `int16_t`, car l'arithmétique est signée ;
- `n` et `z` : les codes conditions (booléens) ;
- `pc` : le compteur ordinal, de 0 à 511.

Le registre SR n'est pas stocké sur 16 bits : N, Z et PC sont trois champs séparés, plus lisibles. Deux codes d'erreur sont ajoutés : `ERR_ADDRESS` (adresse hors mémoire) et `ERR_OVERFLOW` (valeur non représentable sur 16 bits).

Fonctions principales :

- `resolve_address` calcule l'adresse visée (direct, indirect, indexé) ; elle sert aux lectures et aux écritures ;
- `read_operand` donne la valeur de l'opérande (immédiat : valeur de l'instruction, sinon lecture en mémoire) ;
- `update_flags` met à jour N et Z ;
- `jump` fait un branchement ;
- `execute_instruction` : un `switch` avec un `case` par instruction ;
- `step` exécute une étape : lecture dans IR, décodage, PC + 1, exécution.

PC est incrémenté avant l'exécution, ce qui permet à un branchement de simplement le remplacer.

Deux choix à noter. En mode immédiat, l'opérande d'un branchement est une adresse (0 à 511) : on la lit avec `& 0x1FF` pour que les adresses de 256 à 511 ne soient pas vues comme négatives. Dans l'exemple `branch.m2m` du sujet, le commentaire annonce un saut avec BNT alors que N = 0 : on a suivi le tableau des instructions (BNT saute si N = 1).

Tests : neuf programmes écrits en dur dans le `main` (5 + 3, adressages direct, indexé et indirect, branchement pris et non pris, et les erreurs `ERR_OPCODE`, `ERR_ADDR_MODE`, `ERR_ADDRESS`, `ERR_OVERFLOW`).

### Step 3 - Exécution d'un programme

Évolutions par rapport à l'étape 2 :

- `INP` demande un nombre au clavier et le met dans ACC ; une saisie invalide donne `ERR_INPUT`, une valeur de plus de 16 bits donne `ERR_OVERFLOW` ;
- `OUT` affiche ACC sous forme de nombre ;
- seul le port 0 (clavier et écran) est géré, le numéro de port est ignoré ;
- `STP` charge son opérande (code de fin) dans ACC et met le champ `halted` de `Machine` à `true`.

Pour signaler la fin du programme, on a ajouté le champ `halted` plutôt que de changer l'API de `step`. `run_program` répète `step` tant que `halted` est faux et s'arrête à la première erreur. Un programme sans `STP` s'arrête sur `ERR_ADDRESS` en arrivant à l'adresse 512.

`load_program` lit le fichier binaire avec `fread`, directement dans la mémoire, par mots de 16 bits. Elle refuse un fichier introuvable, vide ou de plus de 512 mots. L'ordre des octets est celui de l'ordinateur (poids faible d'abord sur les PC courants) ; l'assembleur écrit dans le même ordre, les deux programmes se comprennent.

Affichage : `print_instruction` affiche une instruction en assembleur (`STA &5`, `LDA *4`, `STA #50`), `print_memory` les mots non nuls de la mémoire. Avec l'argument `debug`, on voit chaque instruction avant son exécution et les registres après, puis la mémoire à la fin. En cas d'erreur, le message et les registres sont affichés.

Tests :

- `step3_addition.bin` : LDA 5, ADA 3, OUT 0, STP 0. Affiche 8.
- `step3_input.bin` : INP 0, OUT 0, STP 0. Affiche le nombre saisi (`echo 42 | ./step3 tests_files/step3_input.bin`).
- `step3_error.bin` : LDA 5 puis un code opération inexistant. Affiche `ERR_OPCODE` et les registres.

### Step 4 - Assembleur : analyse lexicale

Le programme lit un fichier `.m2m` ligne par ligne (`fgets`, 255 caractères maximum par ligne) et repère les mots de chaque ligne dans une structure `AsmLine` : `label`, `opcode` (mnémonique ou directive) et `operand`. Un mot absent reste vide.

`parse_line` suit les règles de la spécification : une ligne qui commence par `*` est un commentaire, une ligne vide est ignorée, un label est le premier mot si la ligne ne commence pas par un blanc (1 à 4 caractères alphanumériques), puis viennent l'instruction et l'opérande, et le reste de la ligne est un commentaire. Les fonctions `skip_blanks` et `read_word` font avancer dans la ligne ; `is_blank` et `is_alnum` sont écrites avec des comparaisons simples.

Erreurs gérées : fichier absent, label invalide, pas d'instruction (label seul), pas d'opérande, ligne trop longue. Une erreur n'arrête pas l'analyse : elle est signalée avec son numéro de ligne, puis le nombre total est affiché.

Une instruction sans opérande est une erreur : le sujet le demande à cette étape, et sans cela un opérande absent ne se distinguerait pas d'un début de commentaire.

Tests :

- `step4_valid.m2m` : l'exemple du sujet (adressages direct et indexé), analysé sans erreur.
- `step4_lexicalerror.m2m` : label trop long, label seul, instruction sans opérande. Les 3 erreurs sont détectées avec le bon numéro de ligne, la ligne avec tabulations est acceptée.

### Step 5 - Assembleur : analyse syntaxique

Le programme vérifie que les mots trouvés sont les bons, dans le bon ordre. Les types `Opcode` et `AddrMode` et le tableau `ALLOWED_MODES` sont recopiés du simulateur (ils seront mis en commun à l'étape 8). On ajoute les directives (`DAT`, `VAR`, `CON`) et la structure `Statement`, résultat de l'analyse d'une ligne (instruction ou directive, mode, opérande sous forme de nombre ou de label).

`analyse_line` fonctionne ainsi :

- si le mot est un mnémonique, `analyse_operand` lit le mode d'adressage et l'opérande, puis `ALLOWED_MODES` vérifie que le mode est permis ;
- si c'est une directive, l'opérande doit être un nombre, et `CON` doit avoir un label ;
- sinon, c'est une erreur (`ASM_ERR_UNKNOWN_OPCODE`).

Le mode se lit sur le premier caractère de l'opérande : rien pour immédiat (`5`, `-5`, `label`), `&` pour direct, `*` pour indirect, `#` pour indexé. Ce qui suit est un nombre (`is_number`, converti avec `atoi`) ou, sinon, un label valide. Le signe `-` n'est accepté qu'en mode immédiat. Le programme doit commencer par une instruction (règle de la spécification).

Choix à noter : mnémoniques en majuscules uniquement ; un symbole fait de chiffres est un nombre, mais `5x` est un label valide ; les valeurs ne sont pas encore contrôlées (étape 7).

Tests :

- `step5_valid.m2m` : instructions dans les modes direct, indirect, indexé et immédiat, les trois directives, des labels en opérande. Analysé sans erreur ; ce programme peut aussi être assemblé puis exécuté.
- `step5_syntaxerror.m2m` : programme qui commence par une directive, mot inconnu, mode interdit (`STA 5`), opérande vide (`LDA &`), `CON` sans label. Les 5 erreurs sont détectées.

### Step 6 - Assembleur : AST et table des symboles

Les labels peuvent être définis après leur utilisation : on ne peut pas traduire directement. Cette étape mémorise le programme analysé (première passe).

L'arbre syntaxique abstrait (AST) est un tableau de taille fixe (512 entrées, comme la mémoire) avec un compteur `count`. Chaque `AstEntry` garde l'adresse en mémoire, le numéro de ligne source et le `Statement` de l'étape 5. La table des symboles est un tableau de `Symbol` (nom du label et valeur) avec son compteur. Un label déjà défini est refusé.

`main` garde une variable `address`, adresse de la prochaine instruction ou donnée, qui commence à 0. `record_line` la fait avancer :

- une instruction ou un `VAR` occupe 1 mot et son label vaut l'adresse de la ligne ;
- `DAT n` occupe n mots et son label vaut l'adresse du premier ;
- `CON n` n'occupe aucun mot et n'a pas d'entrée dans l'AST : son label vaut la constante n.

On vérifie que le programme tient dans la mémoire (512 mots) et que `DAT` réserve au moins 1 mot. Les labels cités en opérande ne sont pas vérifiés ici (étape 7). `print_ast` et `print_symbols` affichent le résultat.

Tests :

- `step5_valid.m2m` (avec `./step6`) : `tab` (`DAT 10`) vaut 4 et occupe les adresses 4 à 13, `val` vaut 14, `ptr` vaut 15, `MAXI` vaut 100, `end` vaut 16.
- `step6_symbolerror.m2m` : label en double, `DAT 0`, `DAT 600` hors mémoire. Les 3 erreurs sont détectées.

### Step 7 - Assembleur : génération du binaire

La seconde passe parcourt l'AST et remplit un tableau `memory` de 512 mots.

- `encode_entry` calcule le mot d'une entrée. Si l'opérande est un label, elle le cherche dans la table des symboles (`ASM_ERR_UNKNOWN_LABEL` s'il n'existe pas), sinon elle utilise le nombre. Une instruction s'encode par `code | mode << 5 | opérande << 7`, l'opérande négatif étant mis sur 9 bits avec `& 0x1FF`. Pour `VAR`, le mot est la valeur elle-même.
- `operand_fits` vérifie que la valeur tient dans le champ opérande : une adresse (modes direct, indirect, indexé, ou branchement en immédiat) doit être de 0 à 511, un immédiat ordinaire de -256 à 255. Sinon : `ASM_ERR_RANGE`.
- `second_pass` place chaque mot à son adresse ; les mots réservés par `DAT` restent à 0.
- `write_binary` écrit les mots avec `fwrite`, dans l'ordre d'octets de l'ordinateur, comme le simulateur les lit.

Le programme s'utilise ainsi : `./step7 programme.m2m sortie.bin [debug]`. Aucun binaire n'est produit s'il y a une erreur, dans l'une ou l'autre passe.

Tests :

- `step7_hello.m2m` : boucle qui affiche un message (codes ASCII) en adressage indexé. Le binaire produit est identique à `step7_hello.bin` (fichier de référence fourni avec le sujet).
- `step7_rangeerror.m2m` : immédiat trop grand, adresse trop grande, label inconnu. Les 3 erreurs sont détectées et aucun fichier n'est créé.

### Step 8 - Qualité du code

Le simulateur (`step3.c`) et l'assembleur (`step7.c`) contenaient du code copié. Il est mis en commun dans `m2m.h` et `m2m.c` :

- `MEM_SIZE`, `Opcode`, `AddrMode`, `ErrorCode` et `Instruction` ;
- les tableaux `MNEMONICS` et `ALLOWED_MODES` ;
- `decode_instruction` (mot vers instruction) et `encode_instruction` (instruction vers mot), deux opérations inverses avec des prototypes symétriques.

`simulator.c` et `assembler.c` ne gardent que ce qui leur est propre. Autres changements : `ASM_ERR_UNKNOWN` devient `ASM_ERR_UNKNOWN_OPCODE` (pour ne pas le confondre avec `ASM_ERR_UNKNOWN_LABEL`), une ligne mal formatée est corrigée, et chaque programme a un commentaire d'en-tête avec son usage.

Le `Makefile` compile tout le projet. Les steps 1 à 7 tiennent chacune dans un seul fichier (`stepN.c` donne `stepN`) ; `simulator` et `assembler` sont compilés avec `m2m.c`.

Tests : les mêmes fichiers que les étapes précédentes. Par exemple, `./assembler tests_files/step7_hello.m2m hello.bin` produit un binaire identique à `step7_hello.bin`, que `./simulator hello.bin` exécute. Les fichiers avec erreurs sont refusés par l'assembleur, sans binaire produit.

### Remarque sur STP

Le sujet est contradictoire : la section A.6 dit que l'opérande de STP est chargé dans ACC, alors que l'exemple `addition.m2m` annonce « Expected final ACC = 8 » avec `STP 0`. Le simulateur suit la section A.6 : un programme terminé par `STP 0` finit avec le code de fin 0. Les programmes de test affichent donc leur résultat avec `OUT`.
