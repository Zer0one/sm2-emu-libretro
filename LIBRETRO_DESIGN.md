# Libretro Design And Framework References

Shared reference: the user's
[Libretro Core Framework](/Users/andrea/dev/libretro-core-framework/FRAMEWORK.md),
adopted on 2026-10-12 for guidelines, GUI contracts, reusable tools and
bidirectional solution exchange. See
[Framework Adoption And Solution Exchange](Docs/LIBRETRO_FRAMEWORK_REFERENCE.md).
Supermodel and TGPulse remain concrete implementation references; inspect their
current code when adapting equivalent behavior. Preserve approved SM2 exceptions
and compatibility. This reference adoption introduces no runtime changes.

Linee guida per le milestone 2 e successive di [PORTING_PLAN.md](PORTING_PLAN.md).
Il primo core software della milestone 2 è implementato: vedere [LIBRETRO.md](LIBRETRO.md).
Sono implementate anche le Core Options Video dei renderer Vulkan/OpenGL, SRAM,
NVRAM, profili di controllo, Netpacket sperimentale, rumble e bilanciamento
audio. Le funzioni ancora aperte sono indicate nella roadmap.

## Struttura per gli aggiornamenti upstream

Requisito dell'utente: facilitare l'integrazione delle versioni future di
`dmanlfc/sm2-emu`, mantenendo la struttura originale e riducendo le divergenze.
Applicare anche il [manifesto generale dei porting](Docs/UPSTREAM_PORTING_MANIFESTO.md):
integrare per default ogni modifica upstream compatibile, adattare al frontend
Libretro e richiedere una scelta solo quando emerge una collisione concreta.

- Concentrare il futuro adattatore in `src/libretro/`, con target CMake proprio:
  ABI e ciclo di vita, callback, opzioni, input e persistenza del frontend.
  Separare questi compiti in file quando serve, evitando un unico file enorme
  oppure un framework generico anticipato.
- Riutilizzare loader, macchina, audio e renderer. L'adattatore dipende dalle
  interfacce della macchina; CPU e hardware restano indipendenti da Libretro.
  Aggiungere solo gli accessi neutrali indispensabili, senza copiare il motore
  né distribuire condizioni `LIBRETRO` nei sorgenti di emulazione.
- Conservare nomi, percorsi e formattazione upstream. Limitare gli agganci al
  build system; preferire impostazioni CMake per target. Tenere le dipendenze
  del frontend fuori dai target condivisi e preservare la build standalone.
- Usare i metadati originali dei giochi; tenere descrittori e preferenze del
  frontend nell'adattatore, senza duplicare l'intero database upstream.

### Reference Identity And Review Boundary

This is the independent Libretro port
[`Zer0one/sm2-emu-libretro`](https://github.com/Zer0one/sm2-emu-libretro),
developed on `main` (`origin`). There is no separate upstream Libretro donor;
Supermodel, TGPulse and the Framework are frontend-convention references, not
SM2 source baselines. The standalone engine reference is
[`dmanlfc/sm2-emu`](https://github.com/dmanlfc/sm2-emu), remote `upstream`.
Preserve this relationship rather than adding a fictitious port upstream.

The 2026-10-29 local reference inspection found this port at
`be696244fc425f55e3c0cab9bc43c03d44b621aa` and the separate standalone checkout
`../sm2-emu-mainstream` at `7db71083ac3419b0c17af74bc6a1640365226238`
(0.9.44). That checkout is not the latest reviewed engine revision: the
[2026-10-20 integration report](Docs/UPSTREAM_GUN_AND_TILE_PRIORITY_2026-10-20.md)
identifies `4a8c9e6bbd9d3709fdafd7143337d2322b9e6eb8`. These identities do not
advance reconciliation or claim the older standalone build matches every
selective import. Record exact old/new engine and core revisions plus dependency
pins for each authorized integration, using Git and the existing focused report.
Do not update or modify the separate standalone checkout to match the core
without explicit user authorization.

Apply the [reference and local-adaptation policy](Docs/UPSTREAM_PORTING_MANIFESTO.md#reference-identity-and-local-adaptations)
when engine changes overlap the adapter or its semantic dependencies. Review
lifetime, configuration and frontend contracts even after a clean merge;
preserve, adapt or retire each affected local benefit with evidence and an
updated explanation in the existing integration change. Do not duplicate a
correction or maintain another patch inventory. For example, the
[native i960 rounding correction](Docs/I960_ROUNDING_RECONCILIATION_2026-10-22.md)
can legitimately differ from a standalone build with the same engine version.
Consult that explanation before classifying a mismatch as a port regression or
discarding comparison evidence; preserve the standalone reference and state the
known difference and verification limits. RPCS3-specific fixes do not transfer
to SM2 merely because they motivated this shared policy.

Punti di integrazione introdotti dalla milestone 1: opzioni e condizioni CMake
per separare standalone/headless; accesso neutrale `sound_board()` su
`Model2MachineBase` e implementazioni nelle quattro varianti. Il runner vive
in `src/headless/` e il confronto in `scripts/compare-headless.py`. Mantenere
questo inventario aggiornato quando cambia la superficie modificata del motore.
The 2026-10-10 CPU package imports upstream direct i960 ROM/work-RAM fetch,
MB86235 program-RAM fetch and settled coprocessor wait skipping. Machine init
binds the existing allocations; reset and state loading retain those allocations.
Host fetch pointers are excluded from serialization, with bus fallback outside
the bounded windows. No Libretro dependency enters CPU/machine code and the
state format stayed 10 for that package. The SCSP depth-index-3 correction is an upstream synthesis
change. See `Docs/UPSTREAM_CPU_SCSP_PACKAGE_2026-10-10.md` for reference revisions,
pointer/state checks and platform limits.
La milestone 2 aggiunge `src/libretro/` e due agganci CMake (opzione e
subdirectory). La persistenza frontend aggiunge alla macchina soltanto viste
neutrali su backup RAM ed EEPROM; formato, import e opzioni restano nell'adattatore.
L'opzione diagnostica Libretro per il controllo CRC aggiunge al loader neutrale
un solo parametro `verify_crc`, abilitato per default: lo standalone e il
runner headless conservano quindi invariato il confronto CRC, mentre il core
può richiedere esplicitamente il fallback per nome senza introdurre header o
callback Libretro nel loader.
The shared-device BIOS follow-up adds one optional, frontend-neutral device
directory argument to `RomLoader::load`. Only the Libretro adapter supplies its
System directory; standalone and headless callers keep the previous default.
The loader keeps the selected device archive separate so device firmware takes
precedence over a copy embedded in the game ZIP without changing parent/game
identification.
The linked-network preset maps only reviewed operator values through the
existing NVRAM adapter; the communication transport remains frontend-neutral.
`SoundBoard` exposes source presence and output gain for the loaded hardware.
The Libretro adapter owns menu values and visibility, while each board applies
gain after its source advances. These gains are frontend settings and are not
serialized as emulated machine state.
La GPU aggiunge `render/vk/pass_context.h`, implementato dal contesto standalone
e dall'adattatore. I passaggi tilemap/poly3D dipendono da questa interfaccia
anziché dal contesto con finestra; shader e algoritmi restano condivisi.
CMake abilita gli shader anche per Libretro Vulkan/OpenGL e compila i passaggi
con entry point risolti dal frontend. Nessun nuovo accesso alla macchina/CPU.
OpenGL riusa i passaggi upstream GL e riceve dal frontend funzioni e framebuffer;
non introduce una finestra SDL né una copia dei renderer nell'adattatore.
The OpenGL abandonment path also clears the whole-polygon geometry buffer
record before destroying the old renderer. This keeps teardown after an
unannounced context loss from unmapping/deleting dead-context buffer names;
normal shutdown still releases the live geometry buffer. See
`Docs/RENDERING_REVIEW_2026-10-09.md` for the source audit and lifecycle evidence.
Gli enhancement GPU del commit upstream `ce59cf5` restano nei passaggi e negli
shader condivisi: l'adattatore espone le scelte tramite Core Options e passa
solo gli identificatori ai renderer. xBR/ScaleFX opera sulle tilemap 2D prima
della composizione col 3D; aspect, scaling finale e shader dell'immagine
completa restano responsabilità del frontend.
Il collegamento tra cabinet usa l'interfaccia neutrale upstream `CommTransport`.
`M2Comm` possiede sia il trasporto sia il protocollo ad anello; la macchina
espone soltanto la communication board comune alle quattro varianti hardware.
`src/libretro/netpacket.*` adatta i frame completi all'interfaccia ufficiale
Libretro Netpacket. L'unica estensione al contratto upstream è `ready()`, che
impedisce al timer di collegamento di partire prima che sia completo il roster
dei cabinet richiesti. L'adattatore riusa dal core Supermodel handshake,
conteggio atteso e roster ordinato; ogni frame Model 2 viene inviato soltanto al
successore, lasciando a `M2Comm` il protocollo hardware ad anello. Per i
trasporti standalone `ready()` coincide con `connected()`. Il motore non
include header Libretro e il core non apre socket. Senza trasporto esterno resta
attivo il `LoopbackTransport` dello standalone per un solo cabinet.

NetBoard v3 distinguishes identity requests from Hello replies. A known peer
must answer a new request after another frontend resets its local roster;
ordinary replies never trigger another reply. Pending copies of both packet
types are deduplicated. This repair stays in `src/libretro/netpacket.cpp` and
does not alter native board enumeration, frame payloads or machine state.
Every participant must update together. The separate native Daytona recovery
procedure is coordinated Restart after a cabinet reboot or disconnection;
transport roster recovery does not itself restart native FF/FE enumeration.
See [network validation](Docs/NETWORK_VALIDATION_2026-10-09.md) for evidence.
The frontend-neutral `M2Comm::role_inputs()` accessor reports the existing FG
and shared role bytes without advancing the flip gate or changing shared RAM.
It extends native link diagnostics only. The attempted Manx TT role-3
adaptation did not pass real frontend qualification and was reverted; native
role predicates and machine save-state layout remain unchanged.

Eccezione hardware condivisa con lo standalone: il workaround BEL in
`src/hw/model2c.cpp` mantiene i parametri temporanei della calibrazione anche
quando la NVRAM contiene già il preset prodotto dal workaround stesso. Senza
questo riconoscimento, `Automatic Initial NVRAM Setup` rende i byte persistenti
validi ma impedisce al percorso precedente, limitato ai byte `0xff`, di
inizializzare la trasformazione usata dal mirino durante la partita. Valori di
calibrazione differenti dal preset non vengono sostituiti.

Correzioni hardware selettive riprese dall'upstream 0.9.7 senza aggiornare la
baseline completa: `b93e73c` lascia scollegati i canali analogici non dichiarati
su Model 2A/2B/2C, affinché restituiscano il valore aperto `0xff`; il solo hunk
Model 2B di `f415009` completava in ordine le scritture INTENA differite usate da
`overrevb` e `overrevba`; è stato poi sostituito dalla temporizzazione generale
descritta sotto. Il bilanciamento dello stesso commit resta nel motore
audio condiviso: `Model2Sound` conserva i coefficienti upstream e l'accessore
neutrale `SoundBoard::set_audio_balance_enabled()` consente all'adattatore di
ripristinare unity gain senza introdurre dipendenze Libretro nell'hardware.
L'opzione globale non duplica la tabella e si applica a tutte le schede SCSP.

Upstream `5ffe64f` now ends an i960 slice after an interrupt-mask write and
commits the new mask two emulated cycles later on all four Model 2 boards. On
Model 2B/C, interrupt requests already accepted under the mask continue to
drive the CPU line until acknowledged. This replaces the Over Rev B/BA and
Model 2C consecutive-write flushes. The slice-stop flags are transient: each
machine clears its flag after the CPU slice, and the i960 resets its flag at
the next run. The existing pending mask and deadline remain in the unchanged
Save State layout. The frontend has
no new option or callback. A focused ROM-free CPU check covers stopping on a
bus write and resuming at the next instruction. At 1,200 frames, old and new
Libretro Over Rev B runs have identical video, PCM and NVRAM hashes, and an old
Save State produces identical 120-frame continuations in both cores. The new
headless runner matches pristine upstream after `5ffe64f` for Over Rev B/BA
(1,800 frames each) and one game on every board variant (300 frames each).
These automated checks do not establish physical controller or RetroArch
gameplay behavior.

The i960 rounding mode `00` always rounds to nearest with ties to even for
`roundr`, `roundrl`, `cvtri` and `cvtril`, following Intel's specification and
MAME PR #16555. The user retired the former optional fix on 2026-10-22. CPU
behavior is shared by standalone, headless and Libretro; no frontend flag or
Core Option remains. The implementation preserves non-finite real values and
signed zero without changing the host thread's rounding mode. The removed flag
was never serialized, so the Save State format is unchanged; old states execute
with the corrected arithmetic after loading. See
`Docs/I960_ROUNDING_RECONCILIATION_2026-10-22.md` for verification.

The 2026-11-02 reconciliation imports upstream `ce6fb94` CPU/SHARC caches,
parallel Software composition, palette/geometry optimizations and shader/API
compatibility changes. The adapter waits before tile decode/palette mutation,
then composes copied frame inputs on render workers; synchronous Render Test
and the existing asynchronous presentation contract remain intact. Transient
i960 analysis is cleared on reset, restore and trace changes; SHARC program
writes and restore invalidate its fetch cache. Neither cache changes serialized
state. The existing host-neutral rounding and anisotropic implementations are
preserved. See [the integration report](Docs/UPSTREAM_0.9.56_INTEGRATION_2026-11-02.md)
for exact reference revisions, semantic adaptations and verification limits.

I metadata di guida sono allineati alle aggiunte upstream fino alla 0.9.9:
`start_gear=4` consegna Daytona e i suoi cloni alla partenza lanciata in quarta
quando la Core Option globale `Automatic Start Gear` è abilitata; disabilitandola
i giochi con cambio a quattro marce partono in prima. L'opzione è abilitata per
default per seguire il comportamento upstream. `drive_protocol` distingue
Daytona, STCC e Sega Rally senza modificare i
profili RetroArch. Il parser conserva entrambi in `GameSpec`; l'adattatore usa
`start_gear` durante l'inizializzazione dell'input e `drive_protocol` nel decoder
frontend-neutral importato dall'upstream. La macchina conserva tutte le scritture
drive-board del frame e il rumble Libretro riceve l'effetto decodificato senza
dipendere da SDL o da un dispositivo specifico.

Il clone `daytonam` mantiene il metadato upstream `protection="daytona-maxx"`.
Il parser lo traduce in un tipo di protezione neutrale e `Model2Original`
decodifica la sola finestra PIC/ROM a `0x00240000`, seguendo la macchina a stati
documentata da MAME. Il frontend non contiene condizioni specifiche per MAXX.

### Versioni locali che distinguono parent e clone

`games.xml` integra versioni descrittive ricavate dai commenti e dalle
registrazioni MAME per evitare che parent e clone risultino indistinguibili:

- `daytona`: `Revision A`; `daytona93`: `1993, Deluxe`;
- `stcc`: `Newer`; `stcco`: `Original`;
- `vstriker`: `Revision A`; `vstrikero`: `Original`.

Questi campi sono una personalizzazione locale dei soli metadata di
presentazione. Se l'upstream introdurrà una distinzione equivalente, adottare la
soluzione upstream; diversamente conservarli durante i futuri allineamenti.

Per ogni aggiornamento, registrare il commit upstream integrato e i riferimenti
dei submodule, rivedere API e metadati modificati e risolvere i conflitti nel
minor numero di punti possibile. Quando autorizzati, tenere distinti i commit
di import upstream, degli accessi generici e dell'adattatore. Lavorare su `main`
rimane compatibile con questa separazione delle modifiche.

Confrontare il port con una build originale della **stessa revisione upstream**:
build standalone e headless, frame/audio/NVRAM sulle quattro varianti e, quando
disponibile, prove reali in RetroArch. Conservare anche il confronto tra vecchia
e nuova baseline: una correzione upstream può cambiare legittimamente gli hash.
La separazione limita i conflitti, ma ogni aggiornamento richiede comunque
revisione e validazione.

On 2026-10-08, upstream `1a60affc251dd9992044013650dbe24075221593` was
backported verbatim into the frontend-neutral M68000 wrapper. It rebinds host
pointers after a state load without changing the serialized format. The full
baseline remains 0.9.13; pending SCSP/DSB2 serializer changes belong with their
audio implementations. See [the verification report](Docs/UPSTREAM_SAVE_STATE_PACKAGE_2026-10-08.md).

On 2026-10-08, renderer fix `277a482` was adapted with upstream geometry
binding 5 retained and the absent replacement-texture binding omitted from
Vulkan descriptor allocation. Shared polygon interpolation remains upstream;
no frontend menus changed. See [the renderer report](Docs/UPSTREAM_TEXTURE_WARP_PACKAGE_2026-10-08.md).

Upstream geometry fix `d0db61c` and shadow-detail fix `2c4e9e2` were
backported on 2026-10-08. The geometry serializer retains two discarded legacy
words to preserve its layout. Five-title legacy-state and replay checks pass;
no menu options changed. See [the package report](Docs/UPSTREAM_GEOMETRY_SHADOW_PACKAGE_2026-10-08.md)
for exact revisions and the controlled upstream reference construction.

## Riferimento verificato

Su richiesta dell'utente, usare il progetto personale
`Zer0one/Libretro-Supermodel`, ramo `supermodel-modern`, come riferimento di
organizzazione e usabilità. Consultato il 9 settembre 2026 al commit
`c99444be536a09f27a1f3dec2731b9ef42b99cdf`, nel checkout adiacente
`../libretro-supermodel-modern`. Il progetto rimane separato e si consulta
in sola lettura; non diventa una dipendenza di SM2.

Fonti nel checkout Supermodel:

- `Src/OSD/libretro/libretro_core_options.h`: categorie, nomi, valori iniziali
  e spiegazioni delle opzioni.
- `Src/OSD/libretro/libretro.cpp`: registrazione Core Options v2, visibilità
  contestuale e descrittori dei dispositivi.
- `Docs/CONTROL_PROFILES.md`: profili per gioco, guida, lightgun e Test/Service.
- `Config/Games.xml` e `Src/OSD/libretro/LibretroInputProfiles.h`: firme dei
  giochi e nomi effettivi dei profili usati nel confronto fra le generazioni.
- `Docs/README.md`: salvataggi gestiti dal frontend e impostazioni NVRAM.

I nomi dei comandi originali e gli alias aggiuntivi riprendono preferenze
esplicite dell'utente. Le altre convenzioni osservate in Supermodel sono
una guida da adattare alle capacità effettive di Model 2.

## Organizzazione delle opzioni

Adottare Core Options v2 con l'ordine di categorie di Supermodel:
**System, Video, Audio, Input, CPU**. Pubblicare una categoria solo quando
contiene opzioni implementate e utili; il primo core software può averne meno.
Usare nomi coerenti per funzioni equivalenti e chiavi proprie con prefisso
`sm2_`, stabili dopo la prima pubblicazione. Verificare il comportamento sui
frontend target quando categorie o visibilità dinamica non sono disponibili.

Equivalent frontend controls must use the same labels, choices, ordering and
saved-value convention across cores. Source Gain follows TGPulse: Auto as the
default (`auto`), Mute (`0`), then 10% through 100% (`10` through `100`).
Use source labels such as `MultiPCM 1 Gain`, `FM (YM3438) Gain` and
`DSB (MPEG) Gain`, without Absolute/Relative suffixes: the final output also
depends on the reference mix and other volume controls.
Auto preserves each machine's reference mix; SM2 resolves Auto to its existing
100% source output. Keep published numeric behavior and keys compatible.
Register saved legacy values before reading them, then expose only an active
legacy value alongside the canonical selector. Do not rewrite frontend files
on read or require an external migration script.

| Categoria | Direzione per SM2 | Quando |
| --- | --- | --- |
| System | Persistenza per gioco; eventuale inizializzazione della sola NVRAM nuova e override espliciti dei campi verificati | Milestone 3; nessun preset prima della validazione |
| Video | Risoluzione nativa 496 × 384; aspect automatico 4:3/16:9 dalla NVRAM con override; selezione dei mirini; scala interna 1×–4×, filtro texture 3D e xBR/ScaleFX sulle tilemap solo con GPU integrata | Implementato |
| Audio | Riproduzione fedele al rate della scheda; eventuali regolazioni specifiche solo se il mixer le supporta e sono utili | Nessuna opzione obbligatoria nel primo core |
| Input | Profili per gioco, modalità delle sorgenti di puntamento, cambio e regolazioni separate di sterzo/acceleratore/freno | Milestone 3 |
| CPU | Soltanto scelte di esecuzione effettivamente disponibili e verificate | Rinviata; nessun overclock o JIT presunto |

Ogni descrizione deve spiegare effetto, giochi/dispositivi interessati e
applicazione immediata oppure dopo riavvio del contenuto. I valori iniziali
devono preservare fedeltà e comportamento della macchina. Le funzionalità
sperimentali vanno indicate come tali, con i limiti verificati.

Supermodel mantiene le regolazioni di guida visibili per prevedibilità,
applicandole soltanto ai profili Driving. Tutte le opzioni non NVRAM restano
sempre visibili; la descrizione dichiara gli eventuali giochi o profili ai quali
si applicano. Soltanto i campi NVRAM sono filtrati per gioco. I descrittori dei
controlli devono sempre corrispondere al gioco caricato e una voce non
applicabile non deve alterare altri profili.

`Aspect Ratio` is a global Video Core Option with `Auto` as its default.
The adapter reads the active cabinet setting from EEPROM for Indy 500 and STCC,
and I/O Type from backup RAM for Super GT 24h. Super GT 24h Type B uses 16:9;
Types A and C use 4:3. The adapter reports the aspect through
`RETRO_ENVIRONMENT_SET_GEOMETRY`; 4:3 and 16:9 remain manual overrides. This
presentation logic belongs in the adapter because it concerns the displayed frame
without changing NVRAM. With Widescreen Mode Disabled, the original rendering is preserved. The optional expansion described below can override the displayed ratio for non-native-capable games on hardware renderers.

## Controlli e preferenze da conservare

Il catalogo proposto per il punto 3.1 è in [CONTROL_PROFILES.md](CONTROL_PROFILES.md),
con firme risolte, varianti, copertura dei set e lacune da verificare.

- Per giochi Model 2 e seguiti Model 3 con controlli equivalenti, conservare
  lo stesso profilo Supermodel: nome, posizioni sul pad e convenzioni delle
  opzioni. Differenze reali aggiungono o rimuovono solo le azioni pertinenti;
  bit e canali diversi si traducono nell'adattatore. Consultare la matrice in
  CONTROL_PROFILES.md, inclusi Soccer e il caso Handbrake di Sega Rally.
- Ricavare i profili dai metadati SM2 in `data/games.xml`, compresi cablaggio,
  polarità, riposo e calibrazione. Non trasferire maschere o valori ADC Model 3:
  in Model 2 anche i canali di sterzo e pedali cambiano tra giochi.
- Nomi basati sulla funzione del comando originale; preservare i comandi
  canonici e aggiungere alias senza sostituirli. Identificare i pulsanti del
  pad anche per posizione South/East/West/North, evitando ambiguità A/B.
  Le etichette Star Wars Trilogy restano un esempio di precisione, non un
  insieme di azioni da introdurre nei giochi Model 2.
- Usare il remapping nativo del frontend. Come riferimento Supermodel,
  prevedere Service su L3 e Test su R3 rimappabili, con variante del dispositivo
  senza questi slot. Il Model 2 attualmente supportato espone soltanto Service A
  e Test A sul Player 1. Verificare eventuali conflitti per ogni profilo.
- Per la guida, il cambio H-Gate/Standard è disponibile dove esiste il selettore
  a quattro marce, mantenendo i comandi sequenziali pertinenti. Lo sterzo resta
  rimappabile e offre risposta Linear/Progressive/FBNeo; sterzo, acceleratore e
  freno hanno intervalli indipendenti con default 100%. Le trasformazioni
  preservano la calibrazione del gioco. I preset numerici particolari di
  Supermodel non sono copiati senza misure SM2.
- Per le pistole, prevedere modalità Standard con sorgenti combinate,
  Lightgun, Mouse, Mouse + Analog Stick e Analog Stick, una volta verificate.
  Distinguere coordinate assolute, movimento relativo e arbitraggio degli
  assi; combinare con OR soltanto pulsanti della stessa azione. Evitare
  suffissi che attribuiscano a un solo dispositivo un'azione condivisa.
- Tenere P1/P2 indipendenti. Ricarica fuori schermo, fuoco secondario e
  calibrazione dipendono dal titolo: non generalizzare il comportamento
  di The Lost World o Star Wars di Supermodel ai giochi Model 2.
- Un profilo sconosciuto richiede fallback esplicito e avviso nel log, senza
  assegnare per somiglianza i controlli di un altro cabinet.
- Una porta 2 limitata a Coin/Start mantiene invariato il profilo del gioco; i
  descrittori disponibili sulla porta esprimono la limitazione senza creare una
  famiglia di profilo separata.
- Air Walkers pubblica quattro porte con lo stesso profilo approvato. Il backend
  mantiene quattro ingressi logici e riproduce la matrice reale: la porta F
  seleziona P1/P2 oppure P3/P4 sulle porte C/D e sulle due linee Start. Questo
  adattamento resta frontend-neutral; l'adattatore Libretro si limita a
  raccogliere le quattro porte RetroPad.

## Persistenza e responsabilità del frontend

La memoria persistente è esposta come SRAM Libretro in un contenitore versionato
che identifica il set e protegge il payload con checksum. Il `.srm` corrente ha
precedenza; in sua assenza il core importa le memorie native senza riscriverle.
La directory save restituita dal frontend viene usata direttamente: il core non
aggiunge un proprio livello `sm2-emu/<gioco>`. Il `.srm` gestito dal frontend e
gli eventuali `<gioco>.nv`/`<gioco>.eeprom` nativi condividono quindi la stessa
directory, anche quando RetroArch l'ha già organizzata per nome del core.
Questo non equivale ai save state.

I save state riusano la serializzazione frontend-neutral upstream 0.9.8. Le
macchine espongono la stessa immagine `SM2STATE` sia su file sia in memoria;
l'adattatore Libretro implementa soltanto `retro_serialize_size`,
`retro_serialize` e `retro_unserialize`, lasciando slot e nomi dei file al
frontend. Il buffer Libretro è fisso a 9 MiB: RetroArch 1.22.2 interroga la
dimensione prima del caricamento del contenuto e considera uno zero come
funzione assente. Il payload reale resta più piccolo ed è completato con zeri.
Il core negozia inoltre `RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS` per
dichiarare la dipendenza da piattaforma ed endianness; il rifiuto del comando
da parte di un frontend precedente costituisce il fallback e non modifica il
formato né i callback di serializzazione.

Magic, supported version, game identity and board are validated before loading.
Truncated/invalid machine payloads roll back to the preceding machine snapshot.
The current machine writer uses format 8; the reader accepts formats 4–8.
Format 4 carries the port's serial lightgun/P3–P4/EAB fields; later formats add
sound scheduler conversion (5), audio history (6), persistent geometry (7)
and local communication queues (8). Data absent from an older archive cannot
be reconstructed merely by accepting its format. The fixed 9 MiB buffer
includes a 96-byte frontend runtime tail. The next save writes format 8 without
rewriting the file that was loaded.

After loading, derived renderer state and queued audio are invalidated and
rumble is stopped; saved cadence, audio delivery remainder, input runtime,
gun-flash state and output DC history are restored from the frontend tail.
An external `Linked Cabinets` session refuses save/load because the peer
Netpacket session is outside the machine archive. Platform/endianness dependence
and Musashi pointer rebinding preclude treating cross-process raw archive
identity as a portable semantic test. Current and historical qualification
scopes are recorded in `Docs/SAVE_STATE_COMPATIBILITY_REVIEW_2026-10-09.md`.

`Automatic Initial NVRAM Setup` è Enabled per default. In assenza sia del `.srm`
sia di NVRAM native valide, i parent supportati ricevono un campione completo
validato prima del primo frame; il core vi applica Country/Nation Export, con
USA come fallback quando Export non è disponibile, e
i valori offline necessari; il core imposta inoltre Daytona su Cabinet=Deluxe e
Super GT 24h su I/O Type=C, senza attribuire questo valore al default originale
del gioco. Motor Raid Deluxe likewise uses Cabinet Type=Twin for automatic
initialization and as the matching NVRAM selector default. Its native acquired
template remains Deluxe; saved NVRAM takes precedence over automatic setup,
and an explicit Deluxe selection remains available. The Twin compound fields,
mirrors and checksum use the existing validated NVRAM writer. Il campione
stabilisce subito un layout integro e
non richiede una modifica tardiva seguita da riavvio. I salvataggi esistenti
restano sempre prioritari; le successive scritture ordinarie del gioco
continuano a essere esportate dal frontend.

I primi override verificati sono `VF2 Difficulty`, `VF2 Country`, `VF2 Display
Type` e `VF2 Drink`, visibili soltanto per `vf2` e autonomi. Come in Supermodel, un interruttore generale `NVRAM Settings`
è Disabled per default; quando è Enabled, ogni parametro mostra soltanto i valori
reali e viene applicato al caricamento. La descrizione di Country documenta
l'effetto collaterale del menu Service originale senza imporlo nel core. Gli
override aggiornano il CRC e non toccano altri campi o calibrazioni.

La scheda lightgun seriale riceve coordinate e stato off-screen come segnali
distinti. L'adattatore Libretro alimenta il secondo esclusivamente da
`RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN` o dalle scorciatoie di ricarica
esplicite; un Mouse arrivato al bordo resta quindi on-screen. La deduzione MAME
basata sul 5% degli estremi calibrati resta confinata all'adattatore standalone,
che non dispone del segnale Libretro. Nel core Libretro la Core Option
`Mouse Edge Off-Screen Reload`, disabilitata per default, può applicare la stessa
soglia esclusivamente a un colpo Mouse Left; non converte in off-screen gli assi
RetroPad né le sole coordinate al bordo.

Affidare al frontend remapping, opzioni per gioco, shader, volume generale,
pausa, screenshot e sincronizzazione della presentazione. Il core comunica
per default la modalità `60 Hz (Default)`. Questa esegue un nuovo frame
macchina per ogni callback a 60 Hz, accelerando gioco e suono di circa il 4,3%,
e ricampiona l'audio al rate dichiarato dalla scheda. La frazione usata per il
conteggio dei campioni resta nello stato Libretro. Evitare una seconda
interfaccia ImGui o nuovi parametri EmulationStation per funzioni già gestite da
RetroArch. Le prove frontend GPU restano indicate nella roadmap.

The timing menu follows the user's cross-core convention: `60 Hz (Default)`
and `57.524 Hz (Native Model 2)`. The stored `sm2_av_timing = "60hz"` value
selects one new machine frame per callback, including when read from an
existing option file; the next save keeps that value. An explicit `native`
setting continues to select the Model 2 cadence. The earlier duplicate-frame
behavior is removed. TGPulse-Next adopts the corresponding Model 1 wording in
its own project chat.

## Power Sled NVRAM Adapter

Power Sled's reviewed per-program NVRAM fields and independent initial images
use the existing adapter engines. The layout gate waits for three concordant
native 28-byte settings blocks and valid numeric ranges; manual writes update
only their proven field copies. No machine implementation or native checksum
is added. Existing SRAM/native saves retain precedence over initial seeding.
Country and conditional ID assignment are not automatically overridden. See
`Docs/POWER_SLED_NVRAM_OPTIONS_2026-10-09.md`.

## Funzioni da valutare separatamente

PowerPC/JIT, New3D/Legacy3D, DSB, widescreen, threading e collegamento tra
cabinet di Supermodel non dimostrano la disponibilità degli equivalenti SM2.
Anche il supporto standalone SM2 a Vulkan, periferiche SDL/evdev, bordi Sinden
e feedback richiede un adattamento alle API e ai driver del frontend.
Rumble e forza direzionale del volante sono capacità distinte: non promettere
force feedback completo da una sola interfaccia di vibrazione.

Il gamepad rumble usa un adattatore isolato in `src/libretro/rumble.*`. Legge
il comando della drive board tramite l'accessore neutrale della macchina e lo
sterzo già acquisito dal frontend, quindi invia strong/weak tramite
`RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE`. La macchina non include header
Libretro e non conosce il dispositivo del frontend. Il modello delle intensità
relative e della durata replica upstream 0.9.7 sulla scala normalizzata
Libretro; il guadagno complessivo resta di RetroArch. La gestione SDL degli effetti temporanei non è
necessaria perché il frontend riceve direttamente lo stato persistente dei due
motori. Reset, unload, errore e disattivazione azzerano sempre entrambi.

Il recoil delle lightgun `evdev` resta una funzione futura specifica della
piattaforma. Non viene mescolato con il gamepad rumble né con i descrittori di
input, perché Libretro non espone un comando recoil lightgun equivalente.

## Verifica prima di dichiarare il supporto

Provare in RetroArch categorie, cambi di opzione, riavvii richiesti,
load/unload tra profili diversi e override per gioco. Confermare che i valori
iniziali mantengano la baseline e che i salvataggi esistenti siano preservati.
Verificare comandi canonici e alias, calibrazione e indipendenza P1/P2 con
dispositivi reali sui frontend dichiarati. Una build o un menu correttamente
visualizzato non dimostrano il funzionamento dei controlli.

## Internal Resolution Extension (2026-10-08)

Upstream `609c3c53f0d8b48555a992df9d4e6fe7da3a86de` is backported for the
shared maximum scale and standalone configuration/menu. The Libretro adapters
expose 1×–8×, default 1×, reusing the common dimension-clamp helper. They keep
requested and effective scale separate, return the effective scale after GPU
initialization, and notify the frontend when the base geometry changes.
The maximum geometry remains sized for the request so context recreation can
restore the requested resolution on a more capable device. No emulated machine,
CPU timing, audio, input mapping or Save State layout changes are required.
See `Docs/UPSTREAM_RESOLUTION_PACKAGE_2026-10-08.md` for verification and limits.

## Shot-Flash Presentation History (2026-10-08)

The `96e0f0e` detector and tile drawing/upload changes are shared with
standalone. The Libretro adapter calls the detector after each emulated frame
for games whose metadata declares a lightgun interface. Hide Shot Flash remains
visible for every game, default Disabled; it is a no-op on other games.

A frontend-neutral `Model2Video::GunFlashState` accessor exposes presentation
history. Machine reset/archive load clears that transient history. Libretro
saves a tagged four-byte representation at offset 76 in its existing 96-byte
frontend tail, restoring it after machine load. Legacy zero-filled reserved
bytes mean empty history. The marker is `0x47460000`, low bits 0–1 store held
triggers, bit 2 the previous press, bit 3 the previous full window and bit 4 the
current suppression. Neither the machine archive nor the 9,437,184-byte ABI
size changes. The tail version remains 1 because older readers ignore this
previously reserved field.

Standalone keeps the upstream transient presentation behavior across loads;
only Libretro uses the reserved frontend extension. No emulated RAM is altered.
See `Docs/UPSTREAM_GUN_FLASH_PACKAGE_2026-10-08.md`.

The 2026-10-18 follow-up imports upstream `1d594ae4822a80d84d436488be971eb39953aaad`:
Virtua Cop can raise the shot mask two frames after the trigger edge. The
shared detector retains ages 0–2 and expires after that, preserving existing
fades, disabled behavior and unmodified emulated RAM. The same four-byte
presentation word now sets bit 10 to identify the age field in bits 11–12
(0/1/2 active, 3 expired). Bit 2 retains the old preceding-press meaning for
older readers. New readers accept legacy bit-2 history and zero-filled tails;
legacy states cannot reconstruct an age they never stored. Other tail flags,
archive format, ABI size and option contract are unchanged. See
`Docs/VCOP_FLASH_TIMING_2026-10-18.md` for bounded replay evidence.

### Split Device Firmware and Power Sled — 2026-10-08

Upstream `600f1c8` supplies Daytona/Desert Tank device-set metadata without
changing their I/O. Preserve frontend system-BIOS priority over embedded
firmware when adapting upstream's conditional archive lookup. Power Sled
`e8d96c1` reuses existing `Inputs::in3` for port E and sets its link offset
to 0x180; it adds no serialized fields or Core Options. The new profile maps
upstream cabinet actions through Libretro and retains preliminary status.
See `Docs/UPSTREAM_ROM_LOADER_PACKAGE_2026-10-08.md` for tests and limitations.

### Sample-Locked Sound Timing and State Versioning — 2026-10-08

Upstream timing patches `def088c` (scheduler/stall/cache subset), `8e1e7c3`
and `71a81e3` now drive the shared sound machine. Frontend gains remain in
the established output stages. No new option or visibility change is needed.
Machine Save State format 5 distinguishes the new scheduler units, while
Archive carries source version 4 during legacy reads so Model2Sound converts
its clock carries without changing field widths. Old cores reject version 5;
new saves retain the fixed Libretro capacity and existing frontend tail.
See `Docs/UPSTREAM_SOUND_TIMING_PACKAGE_2026-10-08.md` for the isolated pristine
reference, four-board adapter comparisons and fresh-process compatibility tests.


### Selective i960 and Area Timing Imports — 2026-10-08

`8a49096`, `7080210`, `e36f757` and `1987d82` add CPU/SHARC corrections,
Virtual-On tile/texture waits and per-area data waits on all four boards.
The existing optional ties-to-even rounding implementation and published
frontend contract are unchanged. Timing remains frontend-neutral; instruction
fetch guards are transient, while existing CPU-control registers already belong
to the machine archive. No new serialized fields or frontend selector are
needed. Original Model 2 retains the port's Daytona Maxx protection branches.
See `Docs/UPSTREAM_I960_PACKAGE_2026-10-08.md` for imports, pristine comparison,
old/new state checks, Linux verification and installed-core RetroArch evidence.


### Audio Balance and Source Auto — 2026-10-08

The upstream SCSP profiles (`abb42bb`, `88d5557`, `cb57c0a`, `3a71c1d`),
original-board output attenuation and Top Skater DSB2 level are derived from
metadata. Enhanced Audio Balance remains Enabled by default. Source Gain Auto
is conveyed separately from manual 100% through the frontend-neutral SoundBoard
setter. Auto uses the enabled game profile; manual percentages replace it for
that source. MultiPCM automatic contributions are summed before the upstream
board-level attenuation, while manual contributions retain the hardware routes.
The obsolete VF2 per-slot profile is removed. Its serialized fields remain in
the published archive layout for compatibility; current metadata and frontend
preferences reapply the new profile on load. No archive-size/version change is
needed. See `Docs/UPSTREAM_AUDIO_BALANCE_PACKAGE_2026-10-08.md`.

## Upstream Control Reconciliation — 2026-10-08

The adapter integrates corrected House of the Dead trigger metadata and
upstream serial-gun endpoint handling. Libretro normalized screen coordinates
already refer to the game image, so standalone window/desktop conversion,
RawInput and evdev ownership are excluded. Native off-screen status remains
independent of on-screen coordinates. Legacy explicit P2 IN2 metadata remains
readable, while the bundled database now uses IN1 bit 1 for every HOTD set.

Top Skater preserves published independent Curving/Slide axes and adds upstream
trigger aliases and D-Pad steering. The user approved Progressive as the
Curving default, retaining Linear through a universally visible Core Option.
Response and alias policy live exclusively in `src/libretro/`; no machine or
archive layout changes. Ski Super G channel corrections
were already present. The user approved independent Swing/Inclining axes as
the core-specific behavior, with optional coupling through frontend binding
in Settings > Input > Port 1 Controls. Do not add a Core Option or Quick Menu
selector. Built-in coupling is only a future reconsideration if frontend
binding limitations or gameplay evidence justify it; exact equivalence of
upstream response and rounding is not established.

## Drive Board and Rumble Reconciliation — 2026-10-08

### Native board replies — 2026-10-18

The Sega Rally port-D command replies from upstream `091bf6a` were already
present. Model 2B/C now return the Indy-family EPR-18261 board's wheel ADC,
status, DIP and centre replies on port D (`e700c39`); the last command remains
the existing drive-board latch. The invalid historical centre `0xff` answers
as neutral `0x80`. Original Model 2 Daytona returns its EPR-16488A replies on
the Model 1 I/O board's IN2 port (`abf667c`). These are machine-side answers
read by the game; they do not change the controller profile or gamepad rumble.

The Indy centre is appended to the version-12 machine Save State payload.
Version-11 images remain readable: the saved command is restored from the
existing latch and the previously unavailable centre starts at `0x80`.
ROM-free Model 2B/C checks exercise replies and both state versions. The
Libretro rumble decoder continues to translate supported impacts to the
frontend's strong/weak gamepad motors; continuous wheel torque has no equivalent
in that interface and is not emitted as rumble.

The neutral shared `src/osd/drive_command.*` decoder is imported verbatim from
upstream `868dce7`, including preceding Daytona spring/Kick and Rally brake/chop
metadata fixes. `DriveProtocol::Indy` is appended to retain the existing enum
values. `drive_protocol="indy"` is parsed and inherited; Indy 500 and Over Rev
metadata select it, with Over Rev drive-board writes now enabled for its family.
No control mappings, audio defaults, Core Option names or archive layout change.

The adapter maps Push/Kick to existing gamepad impacts, including upstream's
Kick direction threshold at 2*256 steering units. Spring geometry and Rally
chop metadata are preserved by the shared decoder for upstream compatibility;
wheel force output is outside the standard rumble adapter. The existing generic
cornering vibration, 12-frame tail and lifecycle stop behavior are preserved.
All new decoded effect fields remain adapter state and are cleared on reset,
load, unload and disable; they are not added to machine archives.

Over Rev's game-side board traffic requires the existing HARDWARE TYPE setting
SEGA STCC. This is the approved Hardware Type core default and automatic initial
override for Over Rev and its parent-compatible clones. The override is applied
to newly seeded templates only, through the existing generic patch/checksum
engine. Keep the acquired native NORMAL (2in1) template unchanged. Existing
frontend/native NVRAM retains precedence, and explicit saved Core Option values
remain respected by NVRAM Settings. See
`Docs/OVER_REV_HARDWARE_DEFAULT_2026-10-09.md` and
`Docs/UPSTREAM_RUMBLE_PACKAGE_2026-10-08.md` for evidence and physical controller
qualification limits.


### Persistent Geometry State and LFO Restore — 2026-10-08

Machine Save State format 7 adds the geometry engine's persistent register and RAM
snapshot (texture/log RAM, polygon RAM, matrices, clip planes, lighting,
texture and window parameters). These values persist across display lists and
cannot be rebuilt from the current buffer RAM alone. Keep this fix frontend-neutral
in Geometrizer; generated polygon/depth pools remain transient. Formats 4/5/6
remain readable without claiming recovery of RAM absent from their archives.
The fixed 9 MiB Libretro buffer and 96-byte frontend tail are unchanged.
MultiPCM restores archived pitch/amplitude LFO steps after rebuilding pointers,
preserving the effect of zero register writes. No Core Option is added.
See `Docs/VIRTUA_COP_SAVE_STATE_REPLAY_2026-10-08.md` for the isolated pristine
serializer probe, exact replay campaign, compatibility evidence and limitations.


### Local Communication State and Set Identification — 2026-10-08

Format 8 includes bounded pending loopback frames and its overflow flag, preserving
single-cabinet communication state independently of external networking. Formats
4/5/6/7 remain readable; their missing queue is cleared on load instead of retaining
future traffic. External transport sessions are not serialized. Libretro's fixed
9 MiB capacity remains unchanged. Keep this fix in the frontend-neutral transport
and M2Comm rather than frontend callbacks.

ROM identification still prefers chip match quality. Resolve exact score ties by
archive stem to distinguish sets with identical chips and different patches, such
as Power Sled Main/Relay. Explicit standalone set selection retains precedence;
renamed ambiguous archives retain catalogue-order fallback. No game-specific
Libretro option or duplicate ROM loader is introduced. See
`Docs/POWER_SLED_PRELIMINARY_VALIDATION_2026-10-08.md` for evidence and limits.


### Power Sled Mixed-Program Netpacket Ring — 2026-10-08

The adapter adds the three Power Sled sets to Linked Cabinets with Disabled /
3 Cabinets only. They share family `powsled`. An optional one-byte HELLO payload
identifies the ROM program: 1 Main, 2 Relay, 3 Slave. A Power Sled roster requires
all three distinct program tags; these are independent of communication RAM,
FG, link ID and operator Ride ID. Existing games keep their empty HELLO payload
and wire version 2. Power Sled had no prior linked-session contract.

`M2Comm`, its MAME-derived ring protocol, Power Sled receive offset `0x180`, and
initial frame size `0x0e00` are unchanged. All new transport identity validation
and native board transition logging live in `src/libretro/`. No upstream-facing
machine modification is needed for this integration. No unverified Automatic
Network Settings or NVRAM offsets are exposed. Actual RetroArch evidence shows
Main 1/3, Relay program 3/3, Slave 2/3 and access to all three Service Menus.
See `Docs/POWER_SLED_SERVICE_MENU_CAMPAIGN.md` for evidence and acquisition gates.


### Power Sled Color Presets And Second Rider — 2026-10-09

ANRS manages reviewed Ride ID colors on `powsledm` and `powsled`: 1 Silver,
2 Red, 3 Black, 4 Yellow, with -1 manual. Playable Power Sled defaults to 1;
`powsledr` offers only r. ROM identity fixes the native role. ANRS is independent
of the manual NVRAM Settings gate.

Power Sled Port 2 supplies independent P2 Entry/Call and analog handlebars.
P1 West and North retain the approved secondary P2 Entry/Call bindings.
Appended neutral `AnalogControl` identifiers and metadata parsing activate the existing machine
I/O callbacks for 5/7; no Libretro callback is added to machine code.
P2 is a rider in the same cabinet, not the Slave network instance. Save State
version 8 and frontend buffer size remain unchanged.

The generic launcher reuses `test-retroarch-netpacket.py`; see
`Docs/LINKED_CABINET_LAUNCHER.md`. The declared ROM list determines programs;
there is no default topology. Main/Slave/Relay uses that transport order.
Power Sled ignores the optional Relay CLI flag.

## Two-Option Network Adapter — 2026-10-17

The current F05/F14 contract and evidence are documented in
`Docs/NETWORK_TWO_OPTION_2026-10-17.md`. Linked Cabinets (-1 Disabled, 2..n)
controls external topology. The communication board stays fitted in local
loopback with Linked Cabinets Disabled, matching upstream.
ANRS (-1 manual, 0 native No Link, positive
IDs, r special role) controls reviewed native settings independently. Preserve
program-implied roles and never derive them from frontend host/client identity.
The adapter retains consuming option-update signals before GET_VARIABLE reads;
Resume coalesces changed native settings/topology into one reset. Frontend
setters are published outside locks and may re-enter display callbacks.

Frontend-neutral machine additions: M2Comm presence gates registers and ticking
(default present for standalone callers), and a mutable program-ROM span allows
guarded Power Sled program variants to be selected between frames before reset.
No machine code depends on Libretro. Program variants remain adapter-owned;
changing topology neither reloads content nor tears down the frontend lobby.
Presence is configuration, not a new serialized hardware field. Save State
restrictions and existing state format are preserved. The frontend retains its
session, send/poll callbacks and clients while machine protocol queues reset.


## Historical Implementation Records

Network option semantics in the dated records below are superseded by the
2026-10-17 contract above. Other implementation evidence remains applicable.

### Power Sled Main Audio Regions — 2026-10-09

The Main approximation now declares the matched Slave audio program
EPR-19466 and sample FPR-19459. The existing frontend-neutral loader searches
the selected archive first and opens the split parent `powsled.zip` / `.7z`
only when required chips are missing. CRC lookup remains enabled. The old
Relay audio chips are absent from the Main definition; Relay retains them.

The small generic loader adjustment gives a known archive name precedence
when all maincpu chips match by CRC, preserving `powsledm` selection after its
audio definition changes. Otherwise the existing whole-set scoring remains.
An incompatible program cannot be selected by filename alone. This also makes
known split sets identifiable before their parent supplies missing regions.
No new metadata schema, emulation branch, Core Option, audio callback or
serialization layout is introduced. Imported changes are limited to the ROM
loader and Main ROM metadata; sound synthesis is unchanged. See
`Docs/POWER_SLED_MAIN_AUDIO_INTEGRATION_2026-10-09.md` for evidence and limits.

### Power Sled Main Ride Caption — 2026-10-10

The Main database patches its two identity-caption selectors to read the
native NVRAM Ride byte instead of the internal role word. Display the same
`THIS IS <COLOR> RIDE` labels as Slave, keeping Main's role and operator/network
behavior intact. Original text/fallback tables and code addresses remain.
This is a Main-only metadata adaptation; no machine or Libretro callback
change. See `Docs/POWER_SLED_MAIN_RIDE_CAPTION_2026-10-10.md`.

### Power Sled Main First-Person Sled Color — 2026-10-10

The Main database selects first-person sled resources from the native NVRAM
Ride byte, preserving the race object index and Main role. Three resource
reads call a byte-load helper in an existing twelve-byte zero gap; neighboring
functions and resource tables remain intact. Paired RetroArch captures verify
Red instead of black with Ride ID Red. Remote/third-person selection paths
are outside this qualification. See
`Docs/POWER_SLED_MAIN_SLED_COLOR_2026-10-10.md`.

### Power Sled Main Mode-Selection Scene — 2026-10-10

The native mode-selection drawing initializer handles rider colors and Relay,
but selects no drawing callback for Master role `0x0200`. Main therefore shows
the mode overlay on a black background. Read the native NVRAM Ride byte only
at this visual selector: two database patch words for Relay-derived Main and
two guarded adapter patch words at the relocated Slave site. Existing drawing
callbacks and assets are reused; Master identity, network/operator paths and
race index are preserved. Paired RetroArch observation demonstrates the missing
scene and its restoration; both normal installed-core donor runs pass linked
race entry and save integrity. Related placement selectors have no demonstrated
defect and are unchanged. See `Docs/POWER_SLED_MAIN_PRESENTATION_2026-10-10.md`.

### Power Sled Master Donor — 2026-10-10

The always-visible System option `sm2_power_sled_master_donor` chooses Relay
(default) or Slave for `powsledm` at content load; other games ignore it.
The adapter loads only CRC-verified Slave maincpu from the current archive or
adjacent `powsled`, validates all patch sites before writing, and adapts its
initializer to Main. Both program bases include the native Ride caption and
first-person sled color fixes, plus the subsequent mode-selection scene fix.
Missing/incompatible requested donors fail
loading. Main identity, I/O, assets, audio, network role and SRAM are preserved.
Save States tag Slave in an unused frontend flag and reject donor mismatches
before machine mutation; legacy untagged states remain Relay. No machine/CPU
frontend dependency or state-size change. Reload content to change the donor.
See `Docs/POWER_SLED_MASTER_DONOR_2026-10-10.md`.

### Manx TT Counted Relay — 2026-10-09

The native Manx TT boot program requires every node, including shared role 3,
to have an ID in 1..count. A frontend-neutral `M2Comm` configuration, enabled
only by the Manx TT family in the Model 2A machine, counts that Relay during
enumeration and assigns a positive ID. Subsequent gameplay qualification also
requires transmitting its own native status slot before the received slot train;
pure forwarding passed boot but blocked race selection. Both vblank and FG-read
paths use the existing shared-RAM send path for this counted node.
The generic role-0 Relay remains uncounted. This content-load configuration
does not add serialized mutable state, frontend callbacks, options or bindings.
See `Docs/MANX_TT_RELAY_INITIALIZATION_2026-10-09.md` for native code evidence,
reference limits, exact old/new baseline and RetroArch qualification.
The race-selection correction, normal-core two-rider races, LIVE camera,
Time Up/ranking/re-entry and unchanged serialization/UI are recorded in
`Docs/MANX_TT_GAMEPLAY_VALIDATION_2026-10-09.md`.


### Manx TT Cabinet Audio And Additional Board — 2026-10-10

The always-visible frontend selector and committed EEPROM policy live in
`src/libretro/manxtt_audio.*`; owned alternate audio regions outlive the machine.
The generic `RomLoader::load_regions` reuses archive lookup, CRC verification
and assembly without loading donor main programs or EEPROMs. It requires every
requested chip even for otherwise optional regions.

`Model2Sound` adds frontend-neutral optional ROM banks and the existing M1
board, with shared host UART fanout, native board clocks, one populated PCM,
existing Gain controls and exact-rate stereo resampling. These shared machine
changes contain no Libretro headers/callbacks. Format 9 persists bank identity,
auxiliary CPU/chips/UART and resampler history while retaining formats 4–8 on
read. Missing required banks/board reject state restoration and trigger rollback.
The main CPU and physical input definitions are unchanged. See
`Docs/MANX_TT_CABINET_AUDIO_2026-10-10.md`.

### Manx TT Deluxe AMS Acknowledgement — 2026-10-10

`src/hw/manxtt_ams.h` owns the minimal acknowledgement state, independently of
the generic drive-board latch. `Model2` connects it through existing parallel
D/E callbacks for the three Manx TT sets only. The native EEPROM Cabinet Type
at byte `0x0a` selects Deluxe (0) or Twin (1) for Revision C/D; the Deluxe-only
program always connects it. Twin keeps its original P2 input. Each I/O access
observes the current cabinet selection; transitions and machine reset clear
the handshake. No frontend callback, Core Option, ROM patch or calibration
write is introduced by this stub. Cabinet audio selection is independent.

Format 10 appends the enable/response bytes to Model 2A serialization and
validates their domain on load. Formats 4–9 have no AMS state and initialize
it to idle; the original legacy file is not rewritten. The fixed Libretro buffer
and other board payloads retain their layouts. This implements native boot
acknowledgements only; motors, position feedback, diagnostic error simulation
and a complete drive-board protocol remain outside its scope. See
`Docs/MANX_TT_MOTION_STUB_2026-10-10.md`.

### Power Sled Master Role And Color — 2026-10-10

The Relay-derived Main retains command role `0x0200` and publishes its native
Ride color separately. ROM-database adaptations in all three Power Sled programs
use that color for the roster, both cabinet counts and rider packet selection;
Main's local race index and native panorama offset follow Ride ID. Command scans
retain the original role identities. The shared native boarding introduction
still constructs four color actors independently of local Ride selection.
Main Silver / Slave Red and the inverse order qualify in bounded RetroArch races.
No generic machine/renderer change, new option or binding is required. These
patches extend an undumped-Main reconstruction and do not authenticate factory
firmware or mixed old/new peer programs. See `Docs/POWER_SLED_MASTER_COLOR_2026-10-10.md`.

### Power Sled Four-Color Menus And Optional Master Archive — 2026-10-10

The ROM database supplies narrow i960 Service Menu patches for Main, Slave
and Relay. The Ride selector always cycles Silver / Red / Black / Yellow,
independently of detected rider count. Main and Relay commit their selected
color to native NVRAM while retaining command roles `0x0200` and `0x0100`.
Relay's value line displays its stored color rather than its fixed role label.
All three per-game NVRAM menus use the same four values; ANS adds `4` Yellow
for Main and Slave only. Relay still offers only ANS `relay`.

The production Power Sled transport accepts one Main, one to three Slaves and
an optional final Relay, with two to five total instances and at most four
riders. The role tags and existing wire format are unchanged. The runner checks
the actual native total instead of assuming three. Existing non-Power-Sled
registration and transport rules remain unchanged.

Frontend-neutral `GameSpec::rom_fallback` names an adjacent donor archive.
The database declares `powsledm` fallback `powsledr`, retaining parent `powsled`.
`RomLoader` preserves primary-chip precedence, opens the donor only for missing
data, then uses parent fallback. Required regions/chips and CRC checks remain
mandatory. A declared fallback fixes the requested game identity even when its
primary archive is absent; ordinary file/CRC identification is unchanged.
Invalid existing archives still fail. Valid empty ZIP entries are recognized.
The Libretro launcher supplies an owned empty content entry when RetroArch
needs an existing file; machine code has no frontend dependency.

Phase 1 documents four-value cycles independently for all three programs;
Phase 2 uses the existing complete, resumable RetroArch recipe and validates
every discrete commit and fresh reload before generating the extended options.
Calibration is not acquired. Details and evidence are retained in
`Docs/POWER_SLED_YELLOW_AND_MASTER_ARCHIVE_REVIEW_2026-10-10.md`.

### Optional Power Sled Master Music — 2026-10-10

`src/libretro/power_sled_audio.*` owns the Power-Sled-family-only, Disabled-default
Relay Audio selector, CRC donor lookup, guarded in-memory i960 patches and
native music-task activation. Only Master content is affected; reload is
required. Original rider/camera/network construction is retained. Generic
`Model2Sound` adds a second existing SCSP/68000 board, tagged serial routing and
an exact-clock PCM mixer, without Libretro headers or frontend callbacks.
EAB and the output filter propagate to the additional board. The adapter
applies an independent Relay Audio Gain after primary SCSP Gain configuration.
Native state writer 11 stores both boards, routing and queue; formats 4–10 stay
readable without the added board. The frontend rejects Master states from a
mismatched Relay Audio setting before mutation. Disabled old/new output and
format-10 continuations match exactly; Enabled ABI replay and a linked RetroArch
race with music pass. Boarding silence follows the original Relay stop/start
sequence and was confirmed by the user. Missing donors/unsupported patch guards
retain original rider audio. See `Docs/POWER_SLED_MASTER_MUSIC_EXPERIMENT_2026-10-10.md`
for the native addresses, qualified recordings, deployment and fidelity limits.

### Experimental Power Sled Standalone Mode — 2026-10-10

The Relay extension keeps native role `0x0100`, runs continuous Attract with
four local native actors and an inert Master status view, and never requests
selection or racing. Its local link initiates a one-node ring independently of
the program role. Guarded Test/Exit support returns to native Attract.
The isolated Relay B_CRX diagnostic counts its single real board after setting
the Relay-presence flag; it does not fabricate rider peers. This guarded
adaptation applies only to Relay Standalone with Linked Cabinets Disabled. See
`Docs/POWER_SLED_RELAY_ATTRACT_2026-10-11.md` for failed candidates, native
addresses, final normal-core verification and deployment boundaries.

`src/libretro/power_sled_standalone.*` contains an adapter-owned, guarded
Master gameplay reconstruction and a separate Relay continuous-Attract
adaptation for one-node loopback. Its family-only System selector defaults to
Enabled and applies only with Linked Cabinets Disabled. Slave and linked
sessions are unchanged; Relay Audio On Master remains independent. The Master
reconstruction rotates four native ownership entries, adapts every race-count
case and maps four self-published competitor records. It redirects the reduced
one-node race dispatcher to the full native constructor, includes all four
owners in attract physics and recognizes local Silver ownership during startup.
The boarding/countdown constructor allocates all four local color tasks instead
of halving the field; this restores Black/Yellow camera and countdown updates.
Native human, AI and physics tasks supply movement; no frontend position
simulation or synthetic Slave packets are used. Only HUD/finish-order filters
include AI as competitors; physical human-node count stays one.
A guarded Standalone-only Exit detour at `0x1c4a0` clears the outgoing Test
command at `0x5293f4`, replays the displaced phase load and resumes native Exit
at `0x1c4a8`. Helper space and instruction/operand guards are checked before
mutation. This prevents one-node loopback from reopening Test after restart;
native cleanup and linked programs retain their original path. A matched
isolated RetroArch replay confirms return to attract.
Content reload is required to switch the patched program or enter linked play;
active standalone retains one-node transport until that reload. Frontend state
flag bit 8 rejects mismatched Standalone configurations before mutation. ABI checks pass;
corrected Red runtime confirms advancing scenes, timer/time extension and
AI-aware ranks, result and GAME OVER. Yellow's normal-core capture confirms
course rendering, 3 / 2 / 1 / GO and an advancing race. The normal installed core
is updated with backup/hash checks; dev remains absent. Yellow also reaches
a 4th result, GAME OVER and moving attract again, with valid persisted color/CRC
and clean process shutdown. An audible repeat confirms native Relay race music
in recorded PCM. Bounded experimental integration is complete; physical devices,
every color/difficulty and factory camera/title fidelity remain unqualified.
See `Docs/POWER_SLED_STANDALONE_EXPERIMENT_2026-10-10.md` for guarded addresses,
retained failed candidates, runtime evidence and deployment status.


### Power Sled Standalone Camera Boundary

The recently installed experimental override branches from `0x18c30` to
`0x18c40`, forcing native camera value 1 for every Ride color. This must not be
called an original single-screen mode. The controlled four-color comparison
confirms the prior color-specific panorama and shows that the override removes
that distinction. The user approves this uniform intro, identified as Silver, for every
Standalone Ride color. This is the accepted port presentation; the installed
binary is retained. Ordinary linked programs and Disabled mode
retain their existing panorama path. See
`Docs/POWER_SLED_COLOR_CAMERA_REVIEW_2026-10-10.md` for evidence and limits.

### Experimental Power Sled Relay Commands On Master — 2026-10-11

`src/libretro/power_sled_commands.*` owns the guarded Master-only operator
remap. System option visible for the Power Sled family only defaults to Enabled and requires reload;
Standalone and Relay Audio remain independent. Native Coin/Start opens selection,
Entry confirms and the original departure sound-task completion emits boarding
command 4 after the model motion ends. Pre-race Entry/Start emits native race
command 5. Call emits Emergency Stop `0x100`; Coin/Start recovers through native
command 1 before reopening selection. The existing Test ownership guard and
native receivers remain. Helpers use verified empty program space; no production
RAM scan, frontend delay or machine-to-Libretro dependency is introduced. Save
State flag bit 9 rejects mismatched command modes before mutation. See
`Docs/POWER_SLED_RELAY_COMMANDS_ON_MASTER_2026-10-11.md` for native addresses,
replay evidence and limits.

### Power Sled System Visibility And Auxiliary SCSP Gain

Explicit user exception: Master (`powsledm`) shows all four Power Sled System
switches; Relay (`powsledr`) shows only Standalone Mode; Slave (`powsled`) and
other sets show none. NVRAM Settings and ANS retain their existing rules. The new Audio option
`sm2_power_sled_relay_audio_gain` uses Auto / Mute (`0`) / 10%..100% and the
usual visible/no-op convention. After configuring primary sound sources, the
adapter applies this separate gain only to the auxiliary SCSP. A frontend-neutral
mutable auxiliary-board accessor mirrors the existing const accessor; no Libretro
headers or callbacks enter the machine. Relay balance is configured from
`powsledr`. Mixer routing, native sound commands, timers and serialization layout
are unchanged. Current bindings are listed in
`Docs/POWER_SLED_CONTROLS_2026-10-11.md`.

### Standalone B_CRX Diagnostic Reconciliation

The native physical-board scan excludes Master/Relay packet headers. In
Standalone, Master also hosts the human rider; the guarded branch at 0x24e8c
retains Master presence and counts this existing board once. Relay and the
three local AI are not additional physical boards. Native zero/excess-count
errors remain possible. The original review retained the native linked program when Standalone
is Disabled. See the startup diagnostic section of
`Docs/POWER_SLED_STANDALONE_EXPERIMENT_2026-10-10.md` for RetroArch evidence.

### Power Sled Single-Rider Attract Records — 2026-10-11

The matched two-rider reference and Main + Relay pair enter the same phase-4
constructor. A single physical rider has three native field records, whereas
`0x45400` always creates four visual actors. The fourth null mapping reads ROM
header bytes as geometry, including `0xfffff980` from address `0x10`.
Database helpers at `0x1f1200` and `0x1f1280` initialize/publish and map the fourth
local attract record only in phase 4 with one physical rider. Later phases and
multi-rider ownership retain native behavior. Master role and announced color
remain separate. Standalone's existing explicit four-record map already covers
this access; its additional AI/race changes remain separate.

B_CRX's Main-board count now belongs to the common reconstructed Main program,
with the Standalone guard expecting that shared word. It counts a real rider
board after its packet arrives, never a fabricated Slave or local AI board.
See `Docs/POWER_SLED_POST_RACE_AND_MASTER_RELAY_2026-10-11.md` for failed candidates,
matched runtime evidence, deployment hashes and remaining qualification limits.

### Power Sled Auxiliary Countdown Routing

The optional Master Relay Audio adapter additionally tags the native countdown
indices as `A0 62 xx`. `Model2Sound` translates this frontend-neutral routing
tag to auxiliary `A0 12 xx`; untagged group 12 stays on rider SCSP. No new
serialization fields or emulation/frontend dependency are introduced. The
adapter's guarded native callback checks the existing local camera index to
avoid duplicate Standalone cues and preserves native countdown checkpoints.
See `Docs/POWER_SLED_PRE_RACE_AUDIO_REVIEW_2026-10-11.md`.

### Power Sled Interrupted Result Sequence Audio

Auxiliary tag `A0 63 xx` maps to native Relay group-zero control. The adapter
uses `A0 63 03` to stop auxiliary audio sequences before switching scenes.
Native result playback ignores ordinary note-off; the driver's group-zero
control ends those one-shot voices without a board reset or gain change.
The separate Relay program uses the same native command on result return.
The three-byte packet buffer and state layout are unchanged; rider MIDI
continues to the primary board. See
`Docs/POWER_SLED_POST_RACE_AND_MASTER_RELAY_2026-10-11.md`.

### Optional Power Sled AI Finish Speed Fix

The Disabled-default experimental System option bypasses only the known native
late-course AI speed-clamp branch in all three Power Sled programs. Program
word guards preserve unknown revisions; the final stop remains unchanged.
Implementation stays in `src/libretro/power_sled_standalone.cpp`, applied once
to the assembled program at load. It introduces no machine/frontend coupling,
archive change or mutable runtime patch. The explicit family-only visibility
exception covers this Power Sled-specific switch.

Per-rider finish/control sound stops remain on the primary rider board. Only
scene-wide stops are adapted to stop the optional auxiliary Relay board.

Result music on the auxiliary board uses a two-callback native stop/start
handoff: retry the stop until accepted, then retry only the start. This keeps
accepted stop packets from starving the start under queue pressure; no
frontend delay, hardware reset or prerecorded music is used.

### Reference ANS Visibility And Power Sled Defaults — 2026-10-11

The user's latest instruction aligns ANS with the current TGPulse-Next
reference: register reviewed per-set ANS only for networking titles, and
hide it when NVRAM Settings is Disabled. Exactly the loaded network title's
entry is visible. This supersedes the briefly requested generic non-network
no-op; that candidate was removed and is not deployed. All playable network
sets default to raw 1; fixed-role Relay sets retain their only permitted
value, relay. Existing raw keys and saved selections are preserved.

Current TGPulse-Next code gates ANS by NVRAM Settings and restores offline
fields with Linked Cabinets OFF. Supermodel documents ANS as pending in its
roadmap. Existing SM2 offline policy is retained; Power Sled ANS selects Ride
color independently of its fixed program role.

Power Sled System order is Standalone, Relay Audio On Master, Relay Commands
On Master, AI Finish Speed Fix, followed by NVRAM Settings. All four default
Enabled and remain family-only under the explicit user visibility exception.
Standalone is ignored in linked sessions. Explicit saved Disabled values are
not rewritten. Relay Audio On Master remains user-controlled with a separate
Relay; mute/disable one source if both instances would otherwise play music.

### Reference Help Text Alignment — 2026-10-11

ANS and NVRAM Settings help now reuse the applicable TGPulse-Next wording for
managed selectors, NVRAM gating, return-to-game application and automatic reset
when persisted values change. SM2's `apply_pending_option` already resets the
machine after a Changed result; this is a description correction, not a new
reset policy. Power Sled help retains its distinct program-selected role and
color selection even with Linked Cabinets Disabled. Fixed Relay help retains
the manual Power Sled Ride ID and Virtual On No Link behavior. Supermodel's
current NVRAM description requires restart and its ANS implementation is pending;
those lifecycle claims are not copied into SM2. The manifesto now explicitly
includes descriptions/help text in mandatory reference comparisons. This
review covers ANS and NVRAM Settings; it does not certify every Core Option's
help text across all projects.

The later F14 Linked Cabinets revision uses one identical help text for every
supported Model 2 game. Program-specific topology remains in the network
documentation and available values, without per-game help suffixes. See
`Docs/NETWORK_TWO_OPTION_2026-10-17.md`.

Verification: normal core rebuilt, save-RAM checks passed and only
`sm2_libretro.dylib` deployed with backup/hash verification. Installed SHA-256
`57de11b44496abe3436e30ace2277d9e959b4ad690046b6521c54462f0598850`.
No emulation behavior changed and no new gameplay run was needed for this
text-only correction. Usage meter remains 5% (integer-rounded).

### Upstream Gun Mapping Integration (2026-10-11)

The shared AnalogChannel point schema/parser and standalone interpolation follow upstream `b4c0931`; Model 2C removes the old BEL calibration seed rather than retaining frontend-specific RAM overrides. The Libretro adapter adds optional RC2 and HOTDP mappings with Custom (SM2-Emu) default and Linear (MAME) selectable, as approved. Gunblade NY now follows the same option convention: Custom uses the imported horizontal point tables and vertical `0x1d–0xa4` range; Linear restores the prior straight-line X mapping and vertical `0x11–0xae` range for both players. These frontend selectors do not alter machine code. BEL initial-template calibration is generated separately from source provenance in `data/bel-calibration-defaults.json`; valid saves remain authoritative. See `Docs/GUN_MAPPING_INTEGRATION_2026-10-11.md`.

### Country Default Priority (2026-10-11)

For reviewed Country/Nation selectors, choose the first supported region in this order: Export, Europe, U.S.A.; preserve the existing default if none is supported. Automatic Initial NVRAM Setup uses the same Option default. Preserve native value encodings/order and explicit saved selections. `scripts/update-country-defaults.py` reapplies this policy after regenerating older diagnostic-derived option data; the catalog audit enforces it. This changes Over Rev (including both inherited clones) and Super GT 24h from USA to Europe.

## Ski Super G Drive Board Acknowledgements — 2026-10-11

Ski-specific command/response wiring belongs in Model2C, independent of the
frontend. PE stores the command in the existing archived drive-board latch;
PD returns the stationary startup acknowledgement (`CE` for zero, `FF` for
nonzero). Reset clears this latch for Ski. Other games keep their previous
callbacks and rumble handling. No archive fields or version changes are needed.
The adapter's obsolete timed Test injection and its Core Option are removed.
See `Docs/SKI_SUPER_G_DRIVE_BOARD_STUB_2026-10-11.md` for program evidence,
qualification and limits; this is not mechanical or full firmware emulation.

## Cornering Rumble Frontend Deadzone — 2026-10-11

Synthetic cornering vibration now consumes the frontend-processed steering
callback with a deliberate 5% rumble-only onset threshold requested in the
subsequent user review. Remaining travel is rescaled to preserve peak strength. It retains its existing full
travel intensity and left/right symmetry, with signed endpoint clamping.
Native impact/kick decoding and its own direction threshold are unchanged;
12-frame tail, disable/reset/unload stops and archive layout are preserved.
No frontend settings query or new Core Option is introduced. See
`Docs/RUMBLE_FRONTEND_DEADZONE_INTERCHANGE_2026-10-11.md`.

## Release Version And Reconciled Upstream Coverage — 2026-10-12

The historical full-import source base is 0.9.13 (`5ddf84a`). Subsequent
selective imports, Libretro adaptations and documented exclusions reconcile
applicable upstream changes through 0.9.44 (`7db7108`). The advertised core
version is therefore 0.9.44.0, not 0.9.13.1. The final component is the port
revision, reset when the reconciled upstream version advances. Follow the
mandatory release gate in `Docs/UPSTREAM_PORTING_MANIFESTO.md`. Dated package
reports retain their original baseline and validation statements as history.
This numbering correction changes no emulation, input, audio or state format.

## Global Controller Profile Type — 2026-10-12

The first Input option is Controller Profile Type (`sm2_controller_profile_type`):
Normal (`normal`) or Normal + Test/Service (`test_service`, default). It controls
all ports and retains each game's native profile, gameplay bindings and specific
cabinet commands. Normal omits supported Test/Service descriptors and polling.
The frontend variable-update path republishes controls on return to gameplay,
without a reset. Both option registration paths use the same choices/default.

Controls advertises one current game-specific JOYPAD type per port; None remains
frontend-owned. Historical reduced JOYPAD subclass IDs remain readable but are
normalized to the global choice; they cannot override it. Inapplicable/unsupported
profiles retain their established conservative behavior. Power Sled P2 emergency,
shutdown and check-cancel commands retain their approved gameplay/cabinet meaning.

Catalog-wide registration/descriptor checks, option order/default/parser checks
and existing input polling checks pass. Isolated RetroArch 1.22.2 macOS with VF2
visibly confirms first placement, both choices, switching in both directions,
unchanged gameplay bindings and Controls listing only None/current profile. The
owned process exits 0 with no residuals; no physical-controller test is claimed.
See `Docs/CONTROLLER_PROFILE_TYPE_FRAMEWORK_INTERCHANGE_2026-10-12.md`.

## Selective Upstream Video And Geometry Imports — 2026-10-18

`05acaf9` moves System 24 tilemap visibility to a VBlank snapshot on all four
Model 2 board variants. The emulated machines retain live Tile RAM for CPU
access, while software video, OpenGL and Vulkan consume the same latched bytes.
The GPU tilemap passes use the latched snapshot generation for uploads; their
previous live-write generation would expose changes before VBlank. Loading a
machine Save State refreshes the snapshot from restored RAM without changing
the serialized format. The shot-flash check now advances the VBlank latch when
its synthetic test writes Tile RAM.

`e7692b6` changes geometrizer opcode `0x1a` to the upstream one-word no-op,
preserving command-stream alignment in Last Bronx. These are selective imports;
they do not advance the reconciled upstream release baseline. Software ABI
smokes, Save State round-trips and matching pristine-upstream headless runs
passed for `pltkids` and `lastbrnx`. The Pilot Kids capture shows `CREDIT: 1`,
and the Last Bronx capture reaches character select. A separate Vulkan host
attempt failed during context initialization (`Vulkan result -9`), before any
rendering; GPU and interactive RetroArch visual confirmation remain distinct.
See `PORTING_PLAN.md` for the other 0.9.45–0.9.51 candidates.

### Super GT 24h Pedal I/O Type — 2026-10-18

Super GT 24h uses the common Sequential + VR2 controller profile: View 1 and
View 2 are independent native inputs on IN1 bits 0x01 and 0x02. Both remain
mapped for every I/O TYPE, although the game uses only View 1 with Type C.
This corrects the earlier VR1-only catalog entry without changing the pedal
calibration or operator selection.

The full `games.xml` from `upstream/main` at `ac373ee` is the catalog baseline.
It adds `drive_board="true"` and `drive_protocol="indy"` for this title, so the
existing Indy decoder can handle native A/B drive-board commands. The upstream
single-view declaration remains overridden by the approved VR2 mapping above.

The frontend continues to supply the approved reversed pedal ADC values and
independent output ranges. The Model 2B I/O mux now adapts only Super GT 24h's
accelerator and brake to the game's active native I/O TYPE: C reads those bytes
directly, while A and B read their complementary polarity. Blank/invalid
backup-RAM I/O TYPE becomes native A, matching upstream `83c6690` and the test
menu. The initial and operator default is B; valid saved NVRAM and user-selected
A/B/C remain authoritative. `Aspect Ratio: Auto` presents B at 16:9 and A/C at
4:3. No new Core Option or frontend curve was added. The machine/renderer Save
State layout is unchanged.

The real I/O-mux check covers A/B/C, both pedals and an unaffected Model 2B
title. The existing C Software ABI result, PCM and NVRAM are unchanged; an A
selection persists through the NVRAM Settings writer. Fresh headless startup
matches pristine upstream at `83c6690` for video, PCM, NVRAM, cycles and CPU
state. On 2026-10-18 the user confirms the preceding Super GT 24h gameplay
tests, including A/B driving response, successful. Operator qualification is
closed; these user results are distinct from the automated I/O-mux checks.

The imported XML also contains upstream `<outputs>` and `side_fill` metadata.
The port does not consume `<outputs>`; the optional widescreen composition now
consumes `side_fill`. Its gun coordinate tables,
including Gunblade NY and Rail Chase 2, are active through the existing parser
and approved RC2 selector. The only catalog divergences retained are the
port-supported Daytona GTX set, Power Sled's reconstructed/link fixes, Super
GT's VR2 mapping and STCC's continuous-force rumble adaptation. This XML import
alone does not advance the advertised upstream version.
Ski Super G's upstream `<outputs>` addition publishes Credits; its existing
Inclining/Swing channels already matched upstream and are unchanged here.

## Daytona GTX Banked Protection — 2026-10-12

`daytona-gtx` is a frontend-neutral Model2Original protection mode derived from
MAME's model2o_gtx_state::gtx_r. The 1 MiB read overlay at 0x02c00000 switches
before returning the triggering byte: FF000 selects bank 1, FF00C/F0003 select
bank 0, FFFFC selects erased bank 2. `prot_data` is 3 MiB with FF-filled holes,
32-bit word-interleaved bank0.bin/bank1.bin. The byte handler composes wider
accesses with per-lane side effects and preserves burst flags and area waits.
The mode gates all overrides; Daytona and MAXX keep their existing paths.

Only GTX serializes its extra bank byte; existing game archive layouts and the
fixed Libretro state capacity remain unchanged. State restore rejects bank >2.
The catalog clone inherits ordinary Daytona content and verified I/O, with CRC
checks and parent/split-device lookup. Service Menu/NVRAM mapping is not assumed
from the parent: the new set has no operator overrides or initial template until
its own documentation is reviewed. See `Docs/DAYTONA_GTX_SUPPORT_2026-10-12.md`.

### Controller Profile Menu Refresh Correction — 2026-10-12

The first test covered republishing after Resume. A user report clarified that
the Controls name stayed stale while remaining in the Quick Menu. The modern
Core Options display callback now republishes the controller type/descriptors
when the global selector changes, even while the machine is paused. A separate
isolated RetroArch 1.22.2 VF2 run verifies Normal in Port 1 Controls without
Resume or restart; the process exits 0. Legacy frontends without this callback
retain the return-to-game refresh. Gameplay polling still follows the selected
option when emulation runs; no machine reset or state change is introduced.
Private evidence: `build-libretro-gpu/validation/controller-profile-type-20261012/menu-refresh/`.


### Widescreen Mode — 2026-10-18

Video places Widescreen Mode immediately after Aspect Ratio. The saved values
are `stretch` (displayed Disabled; default) and `expand_3d` (Expand 3D View Only).
The disabled choice preserves the existing frontend aspect behavior, including
full-image stretch when 16:9 is selected. On Vulkan/OpenGL/GLES, Expand directly
reports 16:9 and adds 83 native columns on each side (662×384 before scaling),
when Aspect Ratio is Auto or 16:9; forced 4:3 suppresses expansion. It does not rewrite that saved selection;
disabling expansion restores its authority. Software and the native-widescreen
families Indy 500, STCC and Super GT 24h retain their prior behavior, including
Auto, cabinet/Service Menu settings and manual overrides.

Upstream `338ce10` supplies the shared geometry/visibility changes, panorama
tracker, side-fill metadata, GPU composition and expanded gun travel. The
adapter retains explicit off-screen status, selectable gun curves, tile RAM
VBlank latching and frontend-owned graphics contexts. HUD layers retain native
proportions; background sides use the upstream per-game panorama/cache/mirror
or black rules. This is not a Stretch 2D mode. The option remains visible for
all games and is inert with Software or native-capable families. Changes apply
on return to game without resetting the machine or reloading content. Existing
state payload layouts remain unchanged. See
`Docs/WIDESCREEN_MODE_INTEGRATION_2026-10-18.md` for verification and limits.

## Sequential Four-Speed Neutral Interval — 2026-10-18

User-approved adaptation of upstream `0ab3b02d0429794d60d097fd5ae9378333ba227c`.
Input option `sm2_gear_shift_neutral_time` is always visible, with 0–500 ms
in 10 ms steps, default/fallback 100. It applies only to four-speed profiles
and their clones; other inputs are unchanged. Hardware device ownership stays
with the frontend. An edge-triggered Shift Up/Down between nonzero gears
retains the destination gear and emits neutral for ceil(ms*57.5245/1000)
native frames, matching upstream rounding; held input does not repeat. Direct
positions/Neutral cancel the timer and take precedence over step buttons.
Zero also cancels a pending timer. Changes apply on Resume without reset;
nonzero values affect subsequent steps. Native two-button shifters are unchanged.

InputRuntime retains the remaining frame count. The existing frontend tail's
first flags word (offset 16) uses formerly zero bits 8–12 for 0–29 remaining
frames. State size/version and machine archives do not change. Old states load
with no pending interval; machine reset clears it. Readers from before this
feature cannot reproduce a pending interval in a newer state. No new public
cross-version or cross-platform state guarantee is introduced. See
`Docs/GEAR_SHIFT_NEUTRAL_TIME_2026-10-18.md` for verification and boundaries.

## Crosshair Artwork And Inactivity — 2026-10-19

The adapter's CrosshairPresentation owns cached user PNGs, per-player activity
timers and deduplicated missing-artwork notices. It consumes normalized virtual
gun activity without changing input arbitration, native game coordinates,
NVRAM or machine timing. Lookup is restricted to the frontend system directory;
image dimensions are checked before decoding with the existing vendored stb
library. The machine and frontend-free runner acquire no image/UI dependency.

CrosshairState shares immutable image data so asynchronous Software frames keep
the correct artwork even after a style switch. All renderers use the same
integer clipped geometry. Built-in GPU reticles keep their existing clear path;
custom RGBA geometry uses the existing ImGui alpha-blended overlay pipeline,
with or without the timing panel. No new per-image GPU resources require
context-loss recovery. Software blends the same geometry into XRGB8888.
Existing Save State layouts are unchanged; presentation timers are transient.

## Direct MAME Audio Corrections — 2026-10-19

SCSP MIDI status reads and partial-write merges are non-consuming; the 68000
bus forwards byte masks. FIFO status/overflow follows MAME b99614c513af. The
MIOVF flag persists in its native bit within the existing saved register image.
MultiPCM follows MAME d65391dcfab3 for voice registers 7–10 and 49093cf0feca for
exponential attack. External YM3413 processing is not part of this integration.

State format 13 distinguishes old selected-AM register 7 from the new attack
register 7. The old eight-byte per-voice register image remains sufficient:
AM depth occupies its existing saved byte, while envelope register values are
reconstructed from the existing Sample fields. Format 4–12 readers remain;
byte counts and Libretro's fixed 9 MiB image are unchanged. New synthesis may
change old-state audio continuation where the corrected behavior is exercised.
See [implementation/evidence](Docs/MAME_AUDIO_INTEGRATION_2026-10-19.md).

## Dead Or Alive 317-0229 — 2026-10-19

The frontend-neutral `Sega3155838Comp` now adapts MAME 6743eb674d07's 317-0229
transform and programmable prefix decoder. Model 2A/2B supply little-endian
words from the existing 32 KiB RAM and decode source/table/output registers,
including partial writes, the discarded first read and read-only register
RAM overlays. The separate busy flag retains MAME's approximate timing.

Archive format 14 serializes 319 device bytes instead of the previous four.
The fixed 9 MiB Libretro image is unchanged. Machine loaders specify a minimum
format of 14 for this protection; other games keep the versioned reader for
formats 4–13. Legacy DOA images are rejected before mutation. Libretro reports
that incompatibility through the existing OSD message interface, with the legacy
message fallback. No fixed-string fallback, new Core Option or NVRAM change is
introduced. See [scope and evidence](Docs/DOA_PROTECTION_REVIEW_2026-10-19.md).

## Tile Priority And Gun Stick Control — 2026-10-20

Upstream `d0c080c` is imported into the shared tile compositor and compute
shader. Tile-layer priority is resolved before assigning the winning pixel to
the back/front 3D surface. The additional pixel tags are derived presentation
data, rebuilt by compose(), without a machine archive change.

Upstream `4a8c9e6` centred aim is adapted in `src/libretro/input.*` as
Gun Analog Stick Control, Relative / Absolute, default Relative, after Gun
Input Mode. It acts immediately for every gun family when stick input is
enabled. The frontend supplies stick values/deadzones/remapping; native gun
tables, calibration and reload routing are unchanged. Combined modes allow
active Mouse or Lightgun takeover; an idle absolute stick cannot steal Mouse
ownership. Stick release recentres after Stick has taken ownership.

Two unused bits in the existing frontend aim-flags word retain per-player
Stick ownership through Save States, leaving the fixed container and archive
version unchanged. Older images read those bits as false; Relative ignores
them. OS device binding and standalone localization changes are not imported.
See [implementation and limits](Docs/UPSTREAM_GUN_AND_TILE_PRIORITY_2026-10-20.md).

## Symmetric Anisotropic Sampling — 2026-10-21

The shared polygon shader fixes the upstream footprint bias by accumulating all
samples from opposing endpoints, without replacing the negative endpoint with
a preloaded centre tap. Signed numerator pairs also preserve symmetry through
float32 and fixed-point conversion. Quality ceilings and native LOD stay
unchanged; Faithful retains its original centre fetch. This is frontend-neutral
and applies to standalone and both Libretro GPU backends. RPCS3's native GPU
sampler configuration was inspected as an architectural reference only.
See [evidence and limits](Docs/ANISOTROPIC_FILTER_AUDIT_2026-10-21.md).

## Native GPU Anisotropic Filtering — 2026-10-21

The approved method selector follows 3D Texture Filtering, retaining all existing
quality values, the Faithful default and the SM2-Emu Shader default method. GPU
Hardware uses normalized native intensity/coverage textures and a native sampler
in Vulkan and OpenGL/GLES. Shared decode/cache data stays in `src/render/`; the
Libretro adapter owns optional Vulkan feature negotiation, option parsing and
fallback notices. Machine code has no frontend dependency, and Save State/NVRAM
formats are unchanged. See [implementation and evidence](Docs/HARDWARE_ANISOTROPIC_FILTER_2026-10-21.md).
