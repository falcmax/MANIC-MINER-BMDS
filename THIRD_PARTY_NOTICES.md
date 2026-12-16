# Crediti e risorse di terze parti

- **Manic Miner** (1983), gioco originale di Matthew Smith, pubblicato originariamente da Bug-Byte. Nome, grafica, mappe, sprite, sequenze e dati del gioco appartengono ai rispettivi titolari dei diritti.
- **SkoolKit / Richard Dymond**: [disassemblato del gioco](https://github.com/skoolkid/manicminer), [documentazione tecnica](https://skoolkit.ca/disassemblies/manic_miner/) e disassemblato della ROM ZX Spectrum. Riferimenti per ricostruire il motore e i dati.
- **BMDS / Jason Howard**: [repository SDK](https://github.com/jthwho/bmds), da installare separatamente; applicare le condizioni di licenza del progetto e dei componenti SDK effettivamente utilizzati.
- **Olimex**: piattaforma ESP32-P4-PC; **Espressif**: ESP32-P4 e toolchain RISC-V.
- Musica di titolo ispirata a *An der schönen blauen Donau* di Johann Strauss II; musica di partita a *In the Hall of the Mountain King* di Edvard Grieg. Le registrazioni specifiche possono avere diritti propri; non sono incluse.

## Prima della pubblicazione

Il porting è indipendente e non ufficiale. L'archivio non include `mm.skool`, `src/rooms_data.h`, file multimediali, firmware BMDS né binari ELF. **Contiene tuttavia tabelle grafiche e dati originali o derivati incorporati nei sorgenti** (ad esempio `cavern.h`, `cold_room.h`, `menagerie.h`, `title_data.h`, `game_over.h`, `hud_font.h`); non si presume che questi dati siano liberamente redistribuibili. La disponibilità pubblica di un disassemblato non equivale a un'autorizzazione di redistribuzione.

Verificare i permessi relativi a tali elementi prima di rendere pubblico il repository o distribuire binari. Se necessario sostituire o separare i dati protetti. Nessuna licenza generale è stata assegnata automaticamente al porting: il titolare del progetto deve scegliere la licenza per le parti di cui dispone dei diritti, senza estenderla a materiale di terze parti.
