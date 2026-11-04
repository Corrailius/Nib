# Recludium — Documentation technique

*Version 0.1 · Éditeur de texte minimaliste pour terminal · C++17 · Linux et Windows (macOS prévu)*

## Introduction

`Recludium` est un éditeur de texte qui fonctionne dans un **terminal** : une fenêtre en mode texte dans laquelle on saisit des commandes et utilise des programmes au clavier, plutôt qu'à l'aide de fenêtres graphiques et d'une souris. Il s'inspire de **nano**, un éditeur simple et très répandu dans les terminaux, mais il est écrit de zéro en **C++17** (la version 2017 du langage C++). Son objectif principal est de consommer le moins de ressources possible : temps processeur, mémoire vive et espace disque.

Dans sa version 0.1, `Recludium` permet d'ouvrir, de modifier et d'enregistrer des fichiers texte sous Linux et Windows. Le projet est développé par une équipe de quatre personnes. Ce document s'adresse aussi bien aux personnes qui rejoignent le projet qu'aux lecteurs qui ne sont pas développeurs. Il explique comment compiler le projet ([§2](#2-compilation-du-projet)), comment ses fichiers sont organisés ([§3](#3-architecture-du-projet)), comment fonctionnent ses principaux composants ([§4](#4-la-couche-plateforme-platformh) à [§10](#10-raccourcis-clavier)), quelles conventions de code suivre ([§11](#11-conventions-de-code)), quelles améliorations restent à apporter ([§12](#12-limites-connues-et-améliorations-envisagées)) et comment contribuer ([§13](#13-guide-de-contribution)). Les termes techniques sont expliqués lors de leur première apparition. Les références et les remerciements figurent à la fin du document ([§14](#14-références) et [§15](#15-remerciements)).

## 1. Objectifs

`Recludium` est un éditeur de texte en terminal, dans l'esprit de nano. Son objectif principal est de consommer le moins de ressources possible :

- **CPU : 0 % au repos.** L'éditeur se met en attente d'une frappe au clavier. Il n'utilise ni minuterie, ni boucle d'attente active (une boucle qui vérifie continuellement si un événement s'est produit), ni redessin périodique de l'écran.
- **RAM : quelques centaines de Ko** pour les petits fichiers. Le tampon de texte commence avec 1 Ko d'espace alloué et double sa capacité lorsque cela devient nécessaire.
- **Stockage : environ 18 Ko** pour l'exécutable Linux et environ 45 Ko pour l'exécutable Windows. Ce dernier est lié statiquement : les bibliothèques nécessaires sont incluses dans le fichier exécutable.
- **Aucune dépendance externe.** Le projet n'utilise ni ncurses (une bibliothèque courante pour l'affichage dans un terminal), ni la bibliothèque standard de modèles du C++ (STL, qui fournit notamment des conteneurs et des outils), ni bibliothèque graphique. C'est le terminal qui se charge de l'affichage.

Ces chiffres sont des estimations. Ils dépendent de l'environnement de compilation et des options utilisées. Ils décrivent l'implémentation actuelle et ne constituent pas des limites garanties pour tous les fichiers et tous les systèmes.

## 2. Compilation du projet

### 2.1 Prérequis

Installez les outils nécessaires à la compilation selon votre système d'exploitation.

| Système | Installation |
|---|---|
| Debian / Ubuntu | `sudo apt install build-essential cmake git` |
| Fedora | `sudo dnf install gcc-c++ cmake make git` |
| Arch Linux | `sudo pacman -S base-devel cmake git` |
| Windows (GCC) | Installez MSYS2. Dans le terminal UCRT64, exécutez : `pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja git`. Ajoutez ensuite `C:/msys64/ucrt64/bin` à la variable `PATH`. |
| Windows (MSVC) | Installez Visual Studio Build Tools et sélectionnez la charge de travail **Développement desktop en C++**. |

**Vocabulaire**

- **CMake** lit le fichier `CMakeLists.txt` et génère les fichiers nécessaires à la compilation du projet.
- **Ninja** est un outil qui exécute rapidement les différentes étapes de compilation.
- **GCC** (du projet GNU) et **MSVC** (de Microsoft) sont des compilateurs : ils transforment le code source en fichiers exécutables.
- **MSYS2** fournit sous Windows un environnement de développement de type Unix, avec GCC et d'autres outils.
- **PATH** est la liste des dossiers dans lesquels le système recherche les programmes lorsqu'une commande est lancée.

### 2.2 Commandes de compilation et d'exécution

Exécutez les commandes suivantes depuis le dossier racine du projet :

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/Recludium fichier.txt
```

Sous Linux, l'option `-G Ninja` est facultative si vous souhaitez utiliser le générateur par défaut de CMake. Sous Windows, l'exécutable se trouve à l'emplacement `build/Recludium.exe`.

Pour créer une version de débogage, ajoutez `-DCMAKE_BUILD_TYPE=Debug` à la première commande :

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

La commande de configuration (la première) n'a normalement besoin d'être exécutée qu'une seule fois. Ensuite, utilisez `cmake --build build` à chaque fois que vous souhaitez recompiler le projet.

### 2.3 Options du compilateur et de l'éditeur de liens

Le fichier `CMakeLists.txt` sélectionne automatiquement le fichier source adapté à la plateforme (`platform_win.cpp` ou `platform_posix.cpp`) et applique des options destinées à réduire la taille de l'exécutable.

- **GCC / Clang :** `-Os -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections`. En mode Release, l'édition de liens utilise également `--gc-sections` et `-s` pour supprimer les sections inutilisées et les informations sur les symboles.
- **MinGW :** la liaison statique (`-static`) est activée afin que l'exécutable ne dépende pas de DLL MinGW externes.
- **MSVC :** `/O1 /GR- /GL`, puis `/LTCG /OPT:REF /OPT:ICF` lors de l'édition de liens.
- **Avertissements :** `-Wall -Wextra` (ou `/W4` avec MSVC) sont activés.

**Vocabulaire**

- Une compilation **Release** produit une version optimisée pour une utilisation normale. Une compilation **Debug** est généralement plus lente, mais sa configuration facilite l'analyse des problèmes à l'aide d'un débogueur.
- Les **exceptions** sont un mécanisme du C++ permettant de signaler et de traiter des erreurs. Le **RTTI** (*Run-Time Type Information*, ou informations de type à l'exécution) permet d'obtenir des informations sur les types d'objets pendant l'exécution du programme. Ces deux mécanismes sont désactivés afin de réduire le surcoût et la taille de l'exécutable.
- L'**édition de liens** est l'étape qui assemble le code compilé et les bibliothèques nécessaires pour produire un exécutable. Ici, l'éditeur de liens supprime également le code inutilisé (`--gc-sections`) et les informations sur les symboles (`-s`) dans les compilations Release.
- La **liaison statique** consiste à inclure les bibliothèques nécessaires dans l'exécutable, plutôt que de dépendre de fichiers de bibliothèques séparés au moment de l'exécution.

## 3. Architecture du projet

Le code source est réparti dans les fichiers suivants :

```text
src/
  main.cpp             état de l'éditeur, affichage, clavier et gestion des fichiers
  buffer.h / .cpp      tampon à trou (gap buffer)
  keys.h               codes de touches communs
  platform.h           seule interface avec le système d'exploitation
  platform_posix.cpp   Linux (et macOS à terme) : termios + séquences ANSI
  platform_win.cpp     Windows : API Console + séquences ANSI
CMakeLists.txt
```

**Vocabulaire**

- **POSIX** désigne un ensemble de normes pour les systèmes de type Unix, notamment Linux et macOS.
- **termios** est l'interface POSIX qui permet de configurer le comportement du terminal.
- Les **séquences d'échappement ANSI** sont des suites d'octets qui commencent par le caractère `ESC` (code 27). Elles demandent au terminal d'effectuer des actions, par exemple déplacer le curseur, effacer une partie de l'écran ou modifier l'apparence du texte.
- L'**API Console de Windows** regroupe les fonctions Windows qui permettent de contrôler une fenêtre de console.
- Un **tampon à trou** est la structure de données utilisée pour stocker le texte du document. Son fonctionnement est expliqué en [§6](#6-le-tampon-de-texte-bufferh--buffercpp).

**Règle architecturale principale :** seuls `platform_posix.cpp` et `platform_win.cpp` peuvent inclure des en-têtes propres au système d'exploitation, tels que `<windows.h>` ou `<termios.h>`. Tout le reste du code — tampon de texte, affichage et logique d'édition — doit rester indépendant du système. Le portage de l'implémentation POSIX vers macOS devrait donc principalement consister à compiler et tester `platform_posix.cpp` sur macOS.

### Schéma des dépendances

```text
main.cpp ──> buffer.h       (structure de données)
    │  └───> keys.h         (codes de touches)
    └──────> platform.h ──> platform_posix.cpp OU platform_win.cpp
```

## 4. La couche plateforme (`platform.h`)

La couche plateforme fournit une interface commune entre l'éditeur et le système d'exploitation. Le reste du programme appelle ces fonctions au lieu d'utiliser directement des API propres à un système.

```cpp
bool term_enter_raw();                    // mode brut + écran alternatif
void term_leave_raw();                    // restaure le terminal (idempotente)
bool term_size(int* rows, int* cols);     // dimensions du terminal
int  term_read_key();                     // bloquant ; renvoie un événement clavier
void term_write(const char* p, size_t n); // écrit des octets UTF-8 / ANSI
```

**Vocabulaire**

- Le **mode brut** (*raw mode*) configure le terminal pour transmettre immédiatement les frappes au programme, sans afficher automatiquement les caractères ni gérer la saisie de ligne. L'éditeur prend lui-même en charge ces opérations.
- L'**écran alternatif** est un écran distinct utilisé pendant l'exécution de l'éditeur. Lorsque celui-ci se ferme, le terminal peut réafficher le contenu qui était présent auparavant.
- **UTF-8** est un encodage des caractères qui utilise de un à quatre octets par caractère Unicode. Les caractères ASCII de base utilisent un seul octet.
- Un **point de code Unicode** est le numéro attribué à un caractère par la norme Unicode.
- Une fonction est dite **idempotente** lorsque plusieurs appels successifs ont le même effet global qu'un seul appel.

| Fonction | Rôle |
|---|---|
| `term_enter_raw` | Désactive l'écho du terminal et la saisie par ligne, puis passe sur l'écran alternatif. Enregistre `term_leave_raw` avec `atexit`. Renvoie `false` si l'entrée standard n'est pas un terminal interactif. |
| `term_leave_raw` | Réaffiche le curseur, quitte l'écran alternatif et restaure les paramètres initiaux du terminal. Elle peut être appelée plusieurs fois sans danger. |
| `term_size` | Renvoie le nombre de lignes et de colonnes du terminal. Si les dimensions ne peuvent pas être déterminées, renvoie 24 × 80. |
| `term_read_key` | Attend un événement clavier. Renvoie un point de code Unicode, une touche spéciale (voir [§5](#5-codes-de-touches-keysh)), `KEY_RESIZE` ou `KEY_EOF`. |
| `term_write` | Écrit un bloc d'octets sur la sortie du terminal en gérant les écritures partielles. |

### 4.1 Implémentation POSIX

L'implémentation POSIX est utilisée sous Linux et devrait également prendre en charge macOS.

- **Mode brut :** `termios` est configuré avec `ECHO`, `ICANON`, `ISIG`, `IEXTEN`, `IXON`, `ICRNL` et `OPOST` désactivés. `VMIN=1` et `VTIME=0` font en sorte que la lecture attende jusqu'à ce qu'une entrée soit disponible.
- **Lecture :** `poll()` est suivi de `read()`, avec un petit tampon de 256 octets. Un seul appel système peut ainsi récupérer plusieurs frappes, comme cela peut arriver lors du collage de texte.
- **Séquences d'échappement :** après réception de `ESC`, le programme attend 30 ms les octets suivants. Si aucun octet n'arrive, la touche est interprétée comme Échap. Dans le cas contraire, le programme décode les séquences `ESC [ ...` et `ESC O ...` (flèches, Début, Fin, Page précédente, Page suivante et Suppr). Les touches modificatrices, comme Ctrl ou Maj combinées à une flèche, sont ignorées : la flèche est traitée comme une touche ordinaire.
- **UTF-8 :** le premier octet indique combien d'octets composent le caractère. La séquence est ensuite décodée en point de code Unicode.
- **Redimensionnement du terminal :** le signal `SIGWINCH` positionne un indicateur. `sigaction` est installé sans `SA_RESTART`, ce qui permet d'interrompre `poll()`.
- **Arrêt :** `SIGTERM` et `SIGHUP` provoquent la restauration du terminal avant que le signal ne prenne effet.

**Vocabulaire**

Les options `termios` suivantes contrôlent le comportement du terminal :

- `ECHO` : affiche les caractères saisis.
- `ICANON` : active la saisie par ligne.
- `ISIG` : transforme certaines combinaisons de touches, comme Ctrl+C et Ctrl+Z, en signaux.
- `IXON` : active le contrôle de flux traditionnel Ctrl+S / Ctrl+Q, qui suspend puis reprend l'affichage du terminal.
- `ICRNL` : convertit les retours chariot reçus, notamment ceux associés à la touche Entrée.
- `OPOST` : active le traitement de la sortie, par exemple la conversion des sauts de ligne.
- `IEXTEN` : active des traitements supplémentaires de la saisie.

Un **appel système** est une demande adressée par un programme au noyau du système d'exploitation, par exemple pour lire ou écrire des données. Un **signal** est une notification envoyée à un processus. `SIGWINCH` indique que la taille de la fenêtre du terminal a changé ; `SIGTERM` et `SIGHUP` signalent des événements liés à l'arrêt du programme. `SA_RESTART` est une option qui relance automatiquement certains appels système interrompus par un signal. Elle n'est volontairement pas activée ici.

### 4.2 Implémentation Windows

- **Entrée :** `ReadConsoleInputW` lit les événements clavier en UTF-16. Les paires de substitution sont recombinées en un seul point de code Unicode. `ENABLE_PROCESSED_INPUT` est désactivé : Ctrl+C est donc reçu comme le caractère 3 au lieu de fermer automatiquement le programme.
- **Sortie :** `ENABLE_VIRTUAL_TERMINAL_PROCESSING` est activé (Windows 10 ou version ultérieure) et la page de code de sortie de la console est réglée sur `CP_UTF8`. Les paramètres d'origine sont restaurés lorsque l'éditeur se ferme.
- **Touches spéciales :** les codes de touches virtuelles Windows (`VK_*`) sont traduits vers les codes communs de l'éditeur. `VK_BACK` devient `KEY_BACKSPACE`.
- **AltGr :** les combinaisons AltGr ne sont volontairement pas filtrées. Sur les claviers AZERTY, AltGr est signalé comme Ctrl+Alt et permet de saisir des caractères tels que `@`, `#`, `{`, `}`, `[` et `]`.
- **Redimensionnement du terminal :** `WINDOW_BUFFER_SIZE_EVENT` est converti en `KEY_RESIZE`.

**Vocabulaire**

- **UTF-16** est l'encodage Unicode utilisé par les API Windows. Il utilise des unités de code de 16 bits. Les caractères situés hors du plan multilingue de base, dont de nombreux emoji, nécessitent deux unités de code : cette paire est appelée **paire de substitution**.
- Une **page de code** associe des valeurs d'octets à des caractères. `CP_UTF8` sélectionne l'encodage UTF-8.
- Les valeurs `VK_*` sont les codes de touches virtuelles de Windows.
- **AltGr** est la touche Alt droite. Sur de nombreuses dispositions de clavier, notamment l'AZERTY français, elle permet de saisir des caractères supplémentaires comme `@`, `#`, `{`, `}`, `[` et `]`.

## 5. Codes de touches (`keys.h`)

Un événement clavier est représenté par un entier de type `int`.

| Valeur | Signification |
|---|---|
| `0` à `0x10FFFF` | Point de code Unicode. Les combinaisons Ctrl + lettre sont reçues sous forme de valeurs allant de `1` à `26`. |
| `>= KEY_SPECIAL_BASE` (`0x110000`) | Touche spéciale : `KEY_UP`, `KEY_DOWN`, `KEY_LEFT`, `KEY_RIGHT`, `KEY_HOME`, `KEY_END`, `KEY_PGUP`, `KEY_PGDN`, `KEY_DELETE`, `KEY_RESIZE` ou `KEY_NONE`. |
| `KEY_EOF` (`-1`) | L'entrée est fermée ou une erreur s'est produite ; l'éditeur se termine. |

Les constantes utiles comprennent `KEY_ENTER` (13), `KEY_TAB` (9), `KEY_ESC` (27), `KEY_BACKSPACE` (127), `KEY_CTRL_O` (15), `KEY_CTRL_Q` (17), `KEY_CTRL_S` (19) et `KEY_CTRL_X` (24). `KEY_NONE` indique une séquence non reconnue, que l'éditeur ignore simplement.

## 6. Le tampon de texte (`buffer.h` / `buffer.cpp`)

### 6.1 Principe du tampon à trou

Le document est stocké dans un seul tableau d'octets. Une zone libre — le **trou** — est conservée à l'endroit où le texte est en cours de modification. Insérer ou supprimer du texte à la position du curseur ne nécessite donc pas de déplacer les données déjà présentes. Déplacer le trou vers une autre position demande un seul appel à `memmove`.

`memmove` est une fonction standard de la bibliothèque C qui copie un bloc de mémoire d'un emplacement à un autre. Contrairement à certaines opérations de copie plus simples, elle fonctionne également lorsque les zones source et destination se chevauchent.

```text
[ texte avant le trou ][ ........ espace libre ........ ][ texte après le trou ]
0                     gap_start                       gap_end              cap
```

Le tampon est représenté par la structure suivante :

```cpp
struct Buffer {
    char*  data;       // mémoire allouée
    size_t cap;        // capacité totale allouée
    size_t gap_start;  // premier octet du trou
    size_t gap_end;    // premier octet après le trou
};
```

La longueur du texte est calculée ainsi :

```text
cap - (gap_end - gap_start)
```

Pour lire l'octet à l'index logique `i`, l'implémentation utilise :

```text
data[i < gap_start ? i : i + gap_size]
```

Ici, `gap_size` correspond à `gap_end - gap_start`. L'index logique désigne la position dans le texte du document, et non directement la position dans le tableau sous-jacent.

### 6.2 Fonctions du tampon

| Fonction | Rôle | Coût |
|---|---|---|
| `buf_init` | Alloue 1 Ko et utilise toute cette zone comme trou initial. | O(1) |
| `buf_free` | Libère la mémoire allouée. | O(1) |
| `buf_len` | Renvoie la longueur du texte. | O(1) |
| `buf_at` | Renvoie l'octet situé à un index donné. | O(1) |
| `buf_reserve` | Garantit qu'il reste au moins N octets libres dans le trou. Double la capacité si nécessaire. | O(n) lors d'un agrandissement, opération rare |
| `buf_insert` | Insère N octets à une position donnée. | O(1) au niveau du trou ; sinon, nécessite un `memmove` |
| `buf_delete` | Supprime N octets après une position donnée. Les octets supprimés sont simplement absorbés par le trou. | O(1) au niveau du trou ; sinon, nécessite un `memmove` |

**Comprendre la colonne « Coût » :** `O(1)` signifie que le temps d'exécution est constant : il reste approximativement le même quelle que soit la taille du document. `O(n)` signifie que le temps nécessaire augmente proportionnellement à la taille `n` du texte.

**Invariants :** `gap_start <= gap_end <= cap`, et `data != nullptr` après `buf_init`. `buf_insert` renvoie `false` si la position se trouve en dehors du texte ou si l'allocation mémoire échoue.

## 7. L'éditeur (`main.cpp`)

### 7.1 État de l'éditeur

La structure `Editor` regroupe l'état de l'éditeur en un seul endroit. Elle contient le tampon de texte ; la position du curseur (`cur`, un **décalage en octets** dans le tampon) ; les dimensions du terminal ; les positions de défilement (`rowoff`, `coloff`) ; la colonne mémorisée pour les déplacements verticaux (`goal`) ; le nom du fichier ; les indicateurs `dirty` (modifié), `crlf` et `quit_warned` ; le texte de la barre de messages ; et le tampon de sortie.

**Vocabulaire**

- Un **décalage en octets** (*byte offset*) est une position mesurée en octets depuis le début du tampon.
- `dirty` indique que le document a été modifié depuis son dernier enregistrement.
- `crlf` indique que le fichier d'origine utilisait les fins de ligne Windows, **CR LF** (retour chariot suivi d'un saut de ligne), plutôt que la fin de ligne Unix **LF** seule.
- `quit_warned` mémorise si un avertissement concernant les modifications non enregistrées a déjà été affiché.

### 7.2 UTF-8 et colonnes d'affichage

Le texte est stocké en UTF-8. Le curseur se déplace caractère par caractère : `prev_char` et `next_char` ignorent les octets de continuation UTF-8 (dont le motif binaire est `10xxxxxx`).

Le calcul de la colonne d'affichage (`disp_col`) ignore lui aussi ces octets de continuation et développe les tabulations sur 8 colonnes (`TABW`).

> **Limite connue :** les caractères larges, comme les caractères chinois et les emoji, sont actuellement comptés comme une seule colonne d'affichage.

### 7.3 Déplacements verticaux

Lors d'un déplacement vers le haut ou vers le bas, la colonne horizontale d'origine est enregistrée dans `goal`. Si la ligne d'arrivée est plus courte, le curseur se place à la fin de cette ligne. Lorsqu'il revient ensuite sur une ligne plus longue, il retrouve la colonne mémorisée. `goal` est réinitialisé à `-1` lorsqu'une autre touche est utilisée.

### 7.4 Gestion des touches (`handle_key`)

`handle_key` renvoie `false` lorsque l'éditeur doit se fermer. Les touches sont traitées de la manière suivante :

- Un caractère affichable (un point de code Unicode supérieur ou égal à 32, à l'exception de 127) est converti en UTF-8 par `utf8_encode`, puis inséré dans le tampon.
- Les autres touches sont traitées dans une instruction `switch`. Cela comprend les déplacements du curseur, Entrée, Tabulation, Retour arrière, Suppr, l'enregistrement et la fermeture.
- Les autres combinaisons de touches avec Ctrl sont ignorées.
- Si l'utilisateur tente de quitter alors que des modifications ne sont pas enregistrées, il doit appuyer une seconde fois sur Ctrl+X (ou Ctrl+Q) pour confirmer.

## 8. Affichage

### 8.1 Organisation de l'écran (inspirée de nano)

L'écran du terminal est organisé de la manière suivante :

```text
ligne 1             barre de titre : nom de l'éditeur, fichier, « Modified », Ln/Col
lignes 2 à N-3      texte du document (les lignes vides restent vides)
ligne N-2           barre de messages, centrée et encadrée par des crochets
lignes N-1 et N     légende des raccourcis (touches affichées en vidéo inverse)
```

Le nombre de lignes disponibles pour le texte du document est `rows - 4`.

### 8.2 Une seule écriture par image

Chaque image de l'écran est construite dans un tampon de sortie extensible (`Out`), puis envoyée à l'aide d'**un seul appel à `term_write`**. Il s'agit d'une optimisation importante de l'affichage : elle réduit le scintillement et limite fortement le nombre d'appels système. L'écran est redessiné uniquement après une frappe au clavier ou un redimensionnement du terminal, jamais à intervalles réguliers.

### 8.3 Séquences ANSI utilisées

| Séquence | Effet |
|---|---|
| `ESC [ ?1049 h` / `l` | Entrer dans l'écran alternatif / le quitter. |
| `ESC [ ?25 l` / `h` | Masquer / réafficher le curseur (pendant le dessin de l'écran). |
| `ESC [ H` | Placer le curseur en haut à gauche. |
| `ESC [ K` | Effacer de la position du curseur jusqu'à la fin de la ligne. |
| `ESC [ 7 m` / `ESC [ m` | Activer la vidéo inverse / rétablir l'affichage normal. |
| `ESC [ ligne ; colonne H` | Placer le curseur à la ligne et à la colonne indiquées. |

Les lignes se terminent par CR LF. Comme `OPOST` est désactivé en mode brut, la conversion des sauts de ligne n'est plus effectuée automatiquement : l'éditeur doit donc écrire explicitement le retour chariot. La dernière ligne de l'écran ne se termine pas par un saut de ligne, afin d'éviter de déclencher un défilement du terminal.

### 8.4 Défilement

Avant l'affichage, `rowoff` et `coloff` sont ajustés pour que le curseur reste visible. Les lignes sont limitées à la largeur du terminal ; le défilement horizontal est contrôlé par `coloff`.

## 9. Gestion des fichiers

- **Ouverture :** les fichiers sont ouverts avec `fopen(..., "rb")`, ce qui empêche Windows de convertir automatiquement les fins de ligne. Le fichier est lu **directement dans le trou du tampon**, sans copie temporaire. Si le fichier n'existe pas, l'éditeur le traite comme un nouveau fichier et affiche le message `"New file"`.
- **Fins de ligne :** le texte est toujours stocké en interne avec des fins de ligne LF. Si la première fin de ligne du fichier est CR LF, l'indicateur `crlf` est activé. Les octets de retour chariot sont supprimés au chargement, puis **réécrits lors de l'enregistrement**.
- **Enregistrement :** les fichiers sont ouverts avec `fopen(..., "wb")` et écrits octet par octet. Le résultat est vérifié à l'aide de `fflush`, `ferror` et `fclose`. L'éditeur affiche ensuite un message de réussite ou d'échec.

## 10. Raccourcis clavier

| Touche | Action |
|---|---|
| Flèches | Déplacer le curseur. |
| Début / Fin | Aller au début / à la fin de la ligne. |
| Page précédente / Page suivante | Remonter / descendre d'une page. |
| Retour arrière / Suppr | Supprimer le caractère avant / après le curseur. |
| Entrée / Tabulation | Insérer un saut de ligne / une tabulation. |
| Ctrl+O ou Ctrl+S | Enregistrer. |
| Ctrl+X ou Ctrl+Q | Quitter (deux pressions si des modifications ne sont pas enregistrées). |

## 11. Conventions de code

- **Conserver un sous-ensemble simple du C++.** Privilégier les fonctions et les structures. Éviter les modèles complexes, les exceptions (`-fno-exceptions`) et le RTTI (`-fno-rtti`).
- **Ne pas utiliser la STL ni `iostream`** (la bibliothèque d'entrées-sorties du C++). Utiliser autant que possible uniquement `<stdio.h>`, `<stdlib.h>` et `<string.h>`. Cela contribue à réduire la taille de l'exécutable et rend le comportement de la mémoire plus explicite.
- **Ne pas allouer de mémoire pour chaque caractère.** Le texte doit rester dans le tampon à trou et le même tampon de sortie doit être réutilisé d'une image à l'autre.
- **Toujours vérifier les valeurs de retour** des fonctions d'allocation mémoire (`malloc`, `realloc`) et des opérations sur les fichiers.
- **Éliminer les avertissements de compilation.** Tous les avertissements signalés par `-Wall -Wextra` doivent être corrigés avant de proposer une modification.
- **Respecter la séparation des plateformes.** Les en-têtes propres au système d'exploitation ne doivent pas être inclus en dehors des deux fichiers `platform_*.cpp`.

## 12. Limites connues et améliorations envisagées

Le tableau suivant présente les limites actuelles et des pistes d'amélioration. Les éléments de la dernière colonne sont des propositions : ils ne sont pas encore implémentés.

| Sujet | Situation actuelle | Amélioration possible |
|---|---|---|
| Gros fichiers | À chaque image, le programme parcourt tout le fichier pour trouver la ligne du curseur et la première ligne visible. Le coût augmente donc avec la taille du fichier. | Mettre en cache un index des lignes et le mettre à jour progressivement. |
| Affichage | Toutes les lignes visibles sont redessinées à chaque image. | Comparer l'image actuelle à la précédente et ne redessiner que les lignes modifiées. |
| Caractères larges | Chaque caractère est compté comme une seule colonne d'affichage. | Ajouter une table de largeurs Unicode couvrant les caractères CJK (chinois, japonais et coréen), les emoji et les caractères combinants (qui s'ajoutent au caractère précédent sans occuper de colonne supplémentaire). |
| Enregistrement | L'éditeur écrit directement dans le fichier d'origine. | Enregistrer d'abord dans un fichier temporaire, puis le renommer pour remplacer l'original. |
| Chargement | Le fichier entier est copié en mémoire. | Étudier `mmap` (un appel système qui projette un fichier en mémoire) avec une *piece table* (une structure qui conserve le fichier d'origine intact et enregistre les modifications séparément). |
| Gestion des signaux | Une situation de concurrence (*race condition*) très rare entre `SIGWINCH` et `poll()` peut retarder la prise en compte d'un redimensionnement jusqu'à la frappe suivante. | Utiliser `ppoll` ou un *self-pipe* (un canal de communication interne dans lequel le gestionnaire de signal écrit pour réveiller le processus en attente). |
| Fonctions manquantes | — | Invite de saisie du nom de fichier (Ctrl+O), recherche (Ctrl+W), annuler / rétablir, couper / coller (Ctrl+K / Ctrl+U), numéros de ligne, fichier de configuration et tests unitaires du tampon. |

## 13. Guide de contribution

### 13.1 Ajouter un raccourci clavier

1. Ajouter la constante dans `keys.h` (par exemple, `KEY_CTRL_W = 23`).
2. Ajouter un `case` dans l'instruction `switch` de `handle_key` (`main.cpp`).
3. Ajouter le raccourci à la légende dans `render` s'il doit être visible par les utilisateurs.

### 13.2 Ajouter un service propre à un système d'exploitation

1. Déclarer la fonction dans `platform.h`.
2. L'implémenter dans **les deux fichiers** `platform_posix.cpp` et `platform_win.cpp`.
3. Depuis le reste du code, appeler uniquement la fonction déclarée dans `platform.h`.

### 13.3 Portage vers macOS

L'implémentation POSIX devrait fonctionner sous macOS. `CMakeLists.txt` utilise déjà `-Wl,-dead_strip` sur les plateformes Apple. Il reste à compiler et à tester l'application, en particulier la gestion des séquences d'échappement dans Terminal.app et iTerm2.

### 13.4 Bonnes premières tâches pour les contributeurs

- Ajouter des tests unitaires (de petits programmes qui vérifient automatiquement une fonction isolée) pour le tampon à trou : insertion au début, au milieu et à la fin ; suppression ; agrandissement de la capacité.
- Ajouter une table des raccourcis et un écran d'aide.
- Implémenter la recherche de texte (Ctrl+W).
- Ajouter la prise en charge d'un fichier de configuration.
- Mettre en place l'intégration continue (exécution automatique de la compilation et des tests à chaque modification) avec GitHub Actions, en compilant sur `ubuntu-latest` et `windows-latest`.
- Tester l'éditeur dans différents terminaux : Windows Terminal, conhost (l'hôte de console Windows), l'ancienne console Windows, GNOME Terminal, xterm et tmux (un outil qui permet de gérer plusieurs sessions de terminal dans une même fenêtre).

## 14. Références

Les ressources suivantes ont servi de références pour la conception et l'implémentation du projet :

- Craig A. Finseth, *The Craft of Text Editing* (1991) : ouvrage de référence sur la conception des éditeurs de texte, notamment les tampons à trou.
- Salvatore Sanfilippo (antirez), [kilo](https://github.com/antirez/kilo) : petit éditeur de texte écrit en C, qui illustre le mode brut du terminal et l'affichage en une seule écriture.
- Paul Williams, [Build Your Own Text Editor](https://viewsourcecode.org/snaptoad/one/build-your-own-text-editor.html) : tutoriel qui reconstruit kilo étape par étape.
- [GNU nano](https://www.nano-editor.org/) : l'éditeur dont la présentation et les raccourcis ont inspiré `Recludium`.
- ECMA-48, *Control Functions for Coded Character Sets* : norme qui définit les séquences de contrôle ANSI.
- [XTerm Control Sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html) : référence détaillée sur les séquences de contrôle des terminaux.
- La documentation Microsoft [Console Virtual Terminal Sequences](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences) : documentation des séquences de contrôle de type ANSI sous Windows.
- [`termios(3)`](https://man7.org/linux/man-pages/man3/termios.3.html) : page du manuel Linux consacrée à la configuration du terminal.
- [RFC 3629](https://datatracker.ietf.org/doc/html/rfc3629) : spécification de l'encodage UTF-8.
- [Unicode Standard Annex #11 — East Asian Width](https://www.unicode.org/reports/tr11/) : informations sur la largeur d'affichage des caractères, utiles pour comprendre la limite décrite en [§12](#12-limites-connues-et-améliorations-envisagées).
- Les documentations de [CMake](https://cmake.org/documentation/), [Ninja](https://ninja-build.org/) et [MSYS2](https://www.msys2.org/) : outils de compilation.

## 15. Remerciements

- Aux auteurs de nano, de kilo et du tutoriel de Paul Williams, dont les travaux ont fourni des exemples et une source d'inspiration.
- Aux projets GCC, CMake, Ninja et MSYS2, qui permettent de compiler l'application sous Linux et Windows.
- À l'équipe de développement : [noms à compléter].
