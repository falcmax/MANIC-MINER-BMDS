# Risorse locali

Questa directory contiene esclusivamente esempi di configurazione. Inserire localmente i file grafici e musicali per cui si dispone dei diritti d'uso. Non sono inclusi nell'archivio e Git li ignora.

| File | Destinazione sulla SD | Note |
|---|---|---|
| `title.png` | `/sd0/p0/manic_miner/assets/title.png` | Preferibilmente 256 × 192, senza bordo; animazione prevista per il layout originale |
| `intro.flac` | `/sd0/p0/manic_miner/assets/intro.flac` | Musica titolo, FLAC; facoltativo |
| `game.flac`, `game.ogg`, `game.mp3` o `game.wav` | stessa directory | Musica partita facoltativa, primo file riproducibile in quest'ordine |
| `audio.cfg` | stessa directory | Esempio volumi e gamepad; facoltativo |
| `title_sync.cfg` | stessa directory | Esempio sincronizzazione; facoltativo |

Il gioco crea `highscore.txt` e `highscore.bak` sulla SD: non copiarli dal repository e non sovrascrivere i record esistenti. Vedere il [README principale](../README.md) per configurazione e comandi.
