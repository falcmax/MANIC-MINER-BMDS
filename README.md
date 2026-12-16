# Manic Miner BMDS

**Versione 1.0.0 · Porting nativo in C per ESP32-P4 / BMDS**

Ricostruzione indipendente del classico *Manic Miner* per ZX Spectrum (1983), progettata per la scheda Olimex ESP32-P4-PC con sistema operativo [BMDS](https://github.com/jthwho/bmds). Il gioco utilizza `libbmdsgame` per finestra, rendering, input e audio; non è un emulatore Z80 e non richiede SDL.

La 1.0.0 promuove la RC1, dopo il riscontro positivo sul dispositivo, senza modificare il motore di gioco. La distribuzione riorganizza i sorgenti, i test, i tool e la documentazione per GitHub.

> **Risorse e diritti:** i file musicali, il PNG originale, `mm.skool`, i dati generati `src/rooms_data.h` e l'ELF non sono distribuiti qui. Alcune tabelle di grafica e dati originali sono però incorporate nei sorgenti. Prima di pubblicare il repository o i binari, verificare i diritti di redistribuzione e scegliere una licenza per il proprio codice. Vedere [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
>
> **Effetti visivi:** il gioco contiene sequenze rapide di colori lampeggianti (morte, bonus, vite extra, demo e Game Over). Sono disponibili opzioni di compilazione per attenuare gli effetti; vedere [Configurazione](#configurazione).

## Caratteristiche

- Tutte le 20 caverne, con mappe, tile, sprite, guardiani e meccaniche speciali basate sul gioco originale.
- Schermata del titolo da PNG, pianoforte animato sincronizzato alla musica FLAC, Willy animato, testo scorrevole e demo automatica.
- Salto, caduta, piattaforme friabili, nastri trasportatori, raccolta oggetti, portali, guardiani orizzontali e verticali, Eugene, Kong Beast, Skylab e raggio solare.
- Riserva d'aria specifica per caverna, bonus progressivo, vite extra ogni 10.000 punti, HUD bitmap, punteggio conservato dopo la morte.
- Transizioni automatiche, morte animata, stivale Game Over e finale con ritorno alla prima caverna.
- Musica in streaming, effetti sonori PCM generati in RAM, volumi indipendenti, mute e pausa.
- Tastiera e gamepad USB (se supportato dal SDK), salvataggio del record sulla microSD, diagnostica su target.
- Compilazione Windows nativa con GCC RISC-V, CMake e Ninja; trasferimento via LAN/SCP.

## Specifiche tecniche

| Parametro | Valore |
|---|---|
| Hardware di riferimento | Olimex ESP32-P4-PC |
| Sistema | BMDS, applicazione userspace ELF |
| Linguaggio | C |
| Risoluzione logica | 256 × 192 pixel |
| Finestra | 512 × 384 pixel, scaling 2× |
| Superficie | RGB565, doppio buffer |
| Area caverna | 256 × 128 pixel, 32 × 16 tile da 8 × 8 |
| Game loop | 50 Hz |
| Simulazione fisica | 50/3 Hz (~16,67 Hz) |
| Vite iniziali | 3 |
| Stack applicazione | 65536 byte |
| Audio | Mixer `libbmdsgame`; PCM mono 16 bit per effetti, frequenza del dispositivo |
| Toolchain di riferimento | Espressif GCC 15.2.0, `esp-15.2.0_20250929` |

## Struttura del repository

```text
Manic_Miner_BMDS_v1.0.0/
├── README.md
├── CHANGELOG.md
├── THIRD_PARTY_NOTICES.md
├── CMakeLists.txt
├── prepare_levels.bat
├── deploy.bat
├── .gitignore
├── .gitattributes
├── .github/workflows/host-tests.yml
├── src/
│   ├── main.c
│   ├── cavern.h
│   ├── cavern_draw.h
│   ├── cold_room.h
│   ├── menagerie.h
│   ├── title_data.h
│   ├── hud_font.h
│   ├── willy_sfx.h
│   ├── air_sfx.h
│   ├── death_anim.h
│   ├── game_over.h
│   ├── finale.h
│   ├── settings.h
│   ├── verify.h
│   └── rooms_data.h         # generato localmente, non incluso
├── tools/prepare_levels.py
├── tests/                   # regressione C, fixture e mock BMDS
├── assets/                  # esempi di configurazione; media locali
└── docs/                    # build Windows, test e pubblicazione
```

Il progetto conserva l'architettura header-only della RC1: `main.c` integra i moduli attraverso gli header. Il motore delle caverne è indipendente dalle API grafiche BMDS; il renderer genera i pixel logici in memoria e `libbmdsgame` li presenta nella finestra. Le risorse delle caverne 4–20 vengono generate come array C. Gli effetti audio non richiedono file WAV esterni.

| Modulo | Responsabilità |
|---|---|
| `main.c` | Stati titolo/partita/demo/Game Over, eventi, audio, caricamento risorse |
| `cavern.h` | Modello caverne, fisica, input, collisioni, punteggio, meccaniche speciali |
| `cavern_draw.h` | Rendering tile/sprite, HUD e raggio solare |
| `cold_room.h`, `menagerie.h`, `rooms_data.h` | Descrittori e dati delle caverne (Central Cavern in `cavern.h`) |
| `title_data.h`, `hud_font.h` | Dati animazioni titolo e font |
| `willy_sfx.h`, `air_sfx.h`, `death_anim.h`, `game_over.h`, `finale.h` | Effetti audio e sequenze speciali |
| `settings.h` | Configurazione e record persistente |
| `verify.h` | Autotest senza GUI/audio |

## Compilazione e installazione

### Aggiornamento dalla RC1 o dalla V0.2.0

La nuova disposizione dei sorgenti richiede **una nuova configurazione CMake**. Per non rischiare di sovrascrivere i dati collaudati, estrarre l'archivio in una directory separata (esempio `C:\BMDS_Projects\ManicMiner-1.0.0`). Non riutilizzare la vecchia `build`.

Da CMD, nella nuova directory, copiare il precedente header di produzione:

```bat
cd /d C:\BMDS_Projects\ManicMiner-1.0.0
copy "C:\BMDS_Projects\ManicMiner\rooms_data.h" "src\rooms_data.h"
```

Adattare i percorsi se necessario. Se l'header precedente non è disponibile, eseguire l'importatore descritto sotto. Mantenere il SDK BMDS funzionante con le due patch Windows e i file già sulla microSD: non serve riflashare la scheda, ritrasferire i media o azzerare il record.

### Prima installazione

Servono Git, Python 3, CMake ≥ 3.21, Ninja, il compilatore RISC-V Espressif e il client OpenSSH Windows per il deploy. Installare il SDK BMDS, preferibilmente nella revisione già collaudata o compatibile con il firmware. Le istruzioni dettagliate per Windows nativo, incluse le correzioni `.exe`, sono in [docs/BUILD_WINDOWS.md](docs/BUILD_WINDOWS.md).

Preparare i dati dei livelli **prima** di configurare CMake:

```bat
prepare_levels.bat
```

Il comando usa `tools/prepare_levels.py` per recuperare `mm.skool` dal repository SkoolKit, oppure riutilizzare il file locale `mm.skool` già presente nella radice. Verifica nomi, copertura e struttura dei blocchi, quindi genera `src/rooms_data.h`. Non usare le fixture sintetiche dei test per una build di gioco.

Alternativa con un file sorgente locale ottenuto legittimamente:

```bat
python tools\prepare_levels.py C:\percorso\mm.skool
```

L'header registra lo SHA-256 del sorgente usato. Conservare una copia locale dell'header e della revisione SDK per riprodurre la propria build.

### Configurazione CMake e build (CMD)

```bat
cmake -S . -B build -G Ninja -DBMDS_ROOT=C:/bmds -DCMAKE_TOOLCHAIN_FILE=C:/bmds/sdk/cmake/bmds-toolchain.cmake
cmake --build build --target manic_miner
dir /s /b build\*.elf
```

Output: `build/manic_miner.elf` (da installare) e `build/manic_miner.debug.elf` (simboli per debug, da tenere sul PC). La prima build compila anche le librerie del SDK.

### Deploy Ethernet

Il server SSH/SCP deve essere già abilitato sulla scheda e accessibile solo dalla LAN. Il batch non memorizza password e non configura chiavi SSH. Valori di default: `bmds-p4.local`, `root`, `/sd0/p0/bin`. Chiudere prima il gioco in esecuzione.

```bat
deploy.bat
```

Il batch compila incrementalmente, controlla l'ELF e lo trasferisce con SCP. Se si usa un altro host, utente o percorso:

```bat
set "BMDS_HOST=192.168.1.50"
set "BMDS_USER=root"
set "BMDS_DEST=/sd0/p0/bin"
deploy.bat
```

Oppure, dopo la build, trasferire manualmente:

```bat
scp build\manic_miner.elf root@bmds-p4.local:/sd0/p0/bin/manic_miner.elf
```

È possibile anche copiare l'ELF direttamente sulla microSD nella directory `bin`.

### Risorse sulla microSD

Per una nuova installazione, creare la directory da terminale **BMDS**:

```sh
mkdir -p /sd0/p0/manic_miner/assets
```

Il percorso atteso è:

```text
/sd0/p0/
├── bin/manic_miner.elf
└── manic_miner/assets/
    ├── title.png
    ├── intro.flac
    ├── game.ogg            # oppure game.flac, game.mp3, game.wav
    ├── audio.cfg           # opzionale
    ├── title_sync.cfg      # opzionale
    ├── highscore.txt       # generato dal gioco
    └── highscore.bak       # generato dal gioco
```

Inserire i propri media nella directory locale `assets/` e, da CMD, trasferire soltanto quelli disponibili:

```bat
scp assets\title.png assets\intro.flac root@bmds-p4.local:/sd0/p0/manic_miner/assets/
scp assets\game.ogg root@bmds-p4.local:/sd0/p0/manic_miner/assets/
```

La musica di partita viene cercata in ordine `game.flac`, `game.ogg` (Vorbis), `game.mp3`, `game.wav`; il primo file riproducibile ha precedenza. La musica del titolo rimane FLAC per leggere la durata dai metadati. Il PNG consigliato è di 256 × 192 senza il bordo Spectrum, con il layout atteso per pianoforte e Willy. Il programma può funzionare anche senza queste risorse, con titolo sostitutivo o senza musica. Gli effetti sonori sono incorporati nell'ELF.

## Avvio e comandi di gioco

Dal terminale BMDS:

```sh
manic_miner
```

| Tastiera | Funzione |
|---|---|
| ENTER / SPAZIO dal titolo | Inizia partita |
| ← / A / O | Sinistra |
| → / D / P | Destra |
| SPAZIO / ↑ durante il gioco | Salto |
| F1 / PAUSE-BREAK | Pausa o ripresa durante la partita |
| H / J / K / L / ENTER durante il gioco | Sola musica di gioco on/off |
| M | Mute generale musica ed effetti |
| ESC | Torna al titolo; dal titolo esce |
| Qualsiasi nuovo tasto in demo | Torna al titolo |

Perdita focus e pausa manuale sono indipendenti. La pausa congela la simulazione e l'audio. Premere F1 per riprendere una pausa manuale anche dopo aver riportato il focus alla finestra.

### Gamepad USB

Richiede che il dispositivo sia riconosciuto da BMDS e che il SDK esponga `BMDS_EVENT_PAD`. Il log iniziale segnala se il supporto è compilato.

| Gamepad | Funzione |
|---|---|
| D-pad sinistra/destra / stick sinistro X | Movimento |
| A Xbox / Croce PlayStation / D-pad su | Salto (A/Croce avvia anche dal titolo) |
| START | Inizio partita / pausa e ripresa |
| SELECT | Torna al titolo / uscita dal titolo |
| Y / Triangolo | Musica di gioco on/off |
| X / Quadrato | Mute generale |
| Pressione pulsante / movimento stick X fuori deadzone in demo | Torna al titolo |

Fino a quattro ID di controller, disconnessione e combinazione con tastiera gestiti. Il remapping nativo Controls non è implementato.

### Comandi del terminale BMDS

Tutte le opzioni sono alternative tra loro; usare un solo argomento. Una partita avviata senza argomenti è l'unica che può aggiornare il record permanente.

| Comando | Funzione |
|---|---|
| `manic_miner` | Gioco normale, dal titolo |
| `manic_miner N` | Pratica dalla caverna N (1–20); poi ENTER |
| `manic_miner --version` | Stampa versione `V1.0.0` ed esce |
| `manic_miner --verify` | Autotest strutturale e simulazione deterministica delle 20 caverne; nessuna finestra, audio o scrittura record |
| `manic_miner --check` | Elenco descrittori, oggetti, guardiani, aria, posizione iniziale |
| `manic_miner --demo` | Avvia demo automatica |
| `manic_miner --extra-life` | Prova soglia vita extra e flash |
| `manic_miner --airbonus` | Prova conversione dell'aria in punti e relativo suono |
| `manic_miner --death` | Prova animazione morte e ripartenza |
| `manic_miner --death-last` | Prova morte ultima vita e Game Over |
| `manic_miner --gameover` | Prova stivale Game Over |
| `manic_miner --finale` | Prova finale ventesima caverna e ritorno alla prima |

### Elenco delle caverne

| N. | Nome | N. | Nome |
|---:|---|---:|---|
| 1 | Central Cavern | 11 | Attack of the Mutant Telephones |
| 2 | The Cold Room | 12 | Return of the Alien Kong Beast |
| 3 | The Menagerie | 13 | Ore Refinery |
| 4 | Abandoned Uranium Workings | 14 | Skylab Landing Bay |
| 5 | Eugene's Lair | 15 | The Bank |
| 6 | Processing Plant | 16 | The Sixteenth Cavern |
| 7 | The Vat | 17 | The Warehouse |
| 8 | Miner Willy meets the Kong Beast | 18 | Amoebatrons' Revenge |
| 9 | Wacky Amoebatrons | 19 | Solar Power Generator |
| 10 | The Endorian Forest | 20 | The Final Barrier |

Per terminare una caverna raccogliere tutti gli oggetti e raggiungere il portale. Ogni oggetto vale 100 punti; il bonus aria viene assegnato progressivamente, poi inizia automaticamente la caverna successiva. Dopo l'ultima caverna il gioco ritorna alla prima conservando punti e vite.

## Configurazione

### Audio e gamepad

Il file opzionale `assets/audio.cfg`, da trasferire sulla SD, contiene:

```ini
intro=0.80
game=0.20
sfx=0.65
air=0.65
music=1
pad_deadzone=10000
```

I guadagni vanno da 0 a 1; `music` vale 0 o 1; la zona morta accetta 4000–28000. Il file è letto all'avvio, con punto decimale e commenti `#`. I toggle di sessione non riscrivono il file. Se si dispone già di una configurazione calibrata, non sovrascriverla.

```bat
scp assets\audio.cfg root@bmds-p4.local:/sd0/p0/manic_miner/assets/
```

### Sincronizzazione pianoforte

`title_sync.cfg` contiene quattro interi separati da spazi (default `0 0 0 1`): silenzio iniziale in ms, silenzio finale in ms, offset dell'animazione in ms (da -5000 a +5000), numero di ripetizioni musicali nel FLAC (1–8). I silenzi devono essere non negativi e la loro somma inferiore alla durata della musica.

```bat
scp assets\title_sync.cfg root@bmds-p4.local:/sd0/p0/manic_miner/assets/
```

### Record

Il gioco legge il massimo valido fra `highscore.txt` e `highscore.bak` e aggiorna la copia con valore minore, verificando la scrittura. Il record migliora durante la partita normale e viene salvato periodicamente o ai checkpoint. Non è garantita la protezione contro guasti della SD. Per azzerarlo eliminare entrambe le copie a gioco chiuso (dopo averne fatto un backup se necessario).

### Opzioni del motore

| File | Macro | Default |
|---|---|---|
| `src/cavern.h` | `CV_DIV` | 3 (frequenza simulazione 50/3 Hz) |
| `src/cavern.h` | `CV_DEMO_STEPS` | 64 (passi per caverna) |
| `src/cavern.h` | `CV_FLASH_EFFECTS` | 1 (0 disabilita diversi flash extra) |
| `src/game_over.h` | `GO_COLOR_CYCLE` | 1 (0 disabilita ciclo colore Game Over) |
| `src/game_over.h` | `GO_HOLD_MS` | 5000 (ms schermata finale Game Over) |

Per queste opzioni è necessaria una nuova build. Le due opzioni colore non eliminano necessariamente tutte le variazioni rapide (in particolare l'animazione morte e il pianoforte): non considerarle una modalità certificata contro la fotosensibilità.

## Test e stato del collaudo

```sh
manic_miner --version
manic_miner --verify
```

L'autotest esegue 256 passi demo + 2048 passi di simulazione per ogni caverna (46.080 aggiornamenti se non incontra errori), verificando limiti, descrittori, invarianti e rendering periodico. Output atteso: `[verify] 20/20 passed. Not a solvability test.`

Test host su Linux con Python 3 e GCC/UBSan:

```sh
python3 tests/test_import.py
```

La suite usa una directory temporanea, non modifica i dati reali di produzione, e verifica i replay dei primi tre livelli, punteggio, effetti audio, progressione, demo, input, configurazione, record e meccaniche speciali. Per le caverne 4–20 usa **fixture sintetiche**, non le mappe reali. Lo stesso comando è configurato in GitHub Actions. Vedere [docs/TEST.md](docs/TEST.md) per i risultati della 1.0.0 e [docs/COLLAUDO.md](docs/COLLAUDO.md) per la checklist hardware.

**Stato:** la RC1 ha ricevuto riscontro positivo sulla scheda. La 1.0.0 cambia versione e struttura, non il gameplay; resta da compilare questa disposizione su Windows e verificare l'ELF sul target. Non è documentato il completamento manuale di tutte le 20 caverne. La simulazione non replica esattamente collisioni, tempi Z80, attribute clash ULA, cheat originale, sintesi musicale o animazione vite sincronizzata a ogni nota.

## Pubblicazione su GitHub

Vedere [docs/GITHUB.md](docs/GITHUB.md) per inizializzazione, commit, tag `v1.0.0`, pubblicazione della release e verifica dei file esclusi. La licenza del progetto e le autorizzazioni per i dati originali devono essere definite prima della pubblicazione pubblica.

## Riferimenti

- [BMDS SDK](https://github.com/jthwho/bmds/tree/main/sdk)
- [Disassemblato Manic Miner – SkoolKit](https://skoolkit.ca/disassemblies/manic_miner/)
- [Repository SkoolKit Manic Miner](https://github.com/skoolkid/manicminer)
- [Changelog](CHANGELOG.md) · [Crediti e diritti](THIRD_PARTY_NOTICES.md)
