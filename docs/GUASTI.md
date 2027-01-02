# Guida ai guasti

Per quando qualcosa si rompe. La [guida](GUIDA.md) spiega che cosa fa il programma, il [manuale tecnico](MANUALE_TECNICO.md) come è fatto il codice; qui si spiega dove guardare, come leggere gli errori e che cosa controllare prima di toccare.

I messaggi d'errore riportati sono veri: sono stati ottenuti rompendo apposta una copia del programma.

1. [Le prime cinque mosse](#1-le-prime-cinque-mosse)
2. [Dal sintomo al file](#2-dal-sintomo-al-file)
3. [Leggere un errore](#3-leggere-un-errore)
4. [Gli strumenti](#4-gli-strumenti)
5. [Il C++ che serve per leggere questo codice](#5-il-c-che-serve-per-leggere-questo-codice)
6. [Le funzioni che reggono tutto](#6-le-funzioni-che-reggono-tutto)
7. [Due percorsi da seguire col dito](#7-due-percorsi-da-seguire-col-dito)
8. [Le regole che non si vedono](#8-le-regole-che-non-si-vedono)
9. [Cose che sembrano sbagliate e non lo sono](#9-cose-che-sembrano-sbagliate-e-non-lo-sono)
10. [Guasti che vengono da fuori](#10-guasti-che-vengono-da-fuori)
11. [Ricette per le modifiche](#11-ricette-per-le-modifiche)
12. [Chiedere aiuto bene](#12-chiedere-aiuto-bene)

---

## 1. Le prime cinque mosse

Prima di leggere codice, in quest'ordine:

**1. Che cosa è cambiato?**

```
git status
git diff
git log --oneline -10
```

Se ci sono modifiche non salvate, il guasto è quasi sempre lì. Se il codice è identico a quando funzionava, è cambiato qualcosa fuori: vai al [capitolo 10](#10-guasti-che-vengono-da-fuori).

**2. I test passano?**

```
cmake --preset debug && cmake --build --preset debug
ctest --preset debug
```

`debug` è più lento ma controlla la memoria. Usalo sempre per cercare un guasto.

**3. Quale strato è rosso?** I test sono divisi come il codice. Parti dal **più basso** che fallisce, perché gli errori salgono:

| Test | Prova | Se è il primo rosso |
|---|---|---|
| `core` | motore, file, coordinate | il problema è in `src/core/` |
| `app` | stato, azioni, storia | `core` è sano, guarda `src/app/` |
| `composed` | rete di ordinamento e macchina di Turing | motore o azioni dell'editor |
| `ui` | gesti e pannelli | sotto è tutto sano, guarda `src/ui/` |

**4. Se è tutto verde ma l'app sbaglia**, il guasto è dove i test non arrivano: `main.cpp`, `desktop.cpp`, `browser.cpp`, l'aspetto del disegno, oppure un caso a cui nessuno ha pensato.

**5. Riproducilo nel modo più piccolo.** Un circuito di tre neuroni che sbaglia vale più di uno da cento.

---

## 2. Dal sintomo al file

| Che cosa vedi | Dove guardare | Funzione |
|---|---|---|
| Un neurone spara quando non deve, o viceversa | `src/core/simulator.h` | `advance` |
| Uno spike arriva al passo sbagliato | `src/core/simulator.cpp` | `Simulator::step` |
| Spike verso il neurone sbagliato | `src/core/network.cpp` | `compile` |
| Un file valido viene rifiutato, o il contrario | `src/core/hxn.cpp`, `src/core/circuit.cpp` | `parseHxn`, `findError` |
| Un file salvato è incompleto o diverso | `src/core/hxn.cpp` | `formatHxn`, `writeHxn` |
| Un'azione non fa nulla | `src/app/state.cpp` | la `apply` di quell'azione |
| La simulazione riparte quando non deve | `src/app/state.cpp` | `replaceCircuit` |
| Annulla salta o perde modifiche | `src/app/state.cpp`, `src/app/history.cpp` | `change`, `History::record` |
| "Modificato" compare o manca a torto | `src/app/state.cpp` | `replaceCircuit`, `write` |
| Contatti nati male o nel verso sbagliato | `src/app/edit.cpp` | `newContacts` |
| Copia o inserimento sbagliati | `src/app/edit.cpp` | `partOf`, `withPiece` |
| Il ritorno a un passo dà uno stato diverso | `src/app/session.cpp` | `Session::goTo`, `Session::step` |
| Il grafico del potenziale non coincide con gli spike | `src/app/session.cpp` | `Session::trace` |
| "Perché ha sparato" elenca cause sbagliate | `src/app/session.cpp` | `Session::explain` |
| Velocità sbagliata, o finestra che si blocca | `src/app/state.cpp` | `tick` |
| Il clic prende l'elemento sbagliato | `src/ui/geometry.cpp` | `hitTest` |
| Un trascinamento fa la cosa sbagliata | `src/ui/gestures.cpp` | `startDrag`, `release` |
| Corsie, ventaglio o numero sul ponte sbagliati | `src/ui/geometry.cpp` | `shapeOf`, `connect` |
| Una curva parte dal lato sbagliato | `src/ui/geometry.cpp` | `sideTowards`, `shapeOf` |
| Neuroni o sinapsi disegnati male | `src/ui/circuit_view.cpp` | `drawCircuit` |
| Una scorciatoia non risponde | `src/ui/ui.cpp`; per le frecce `src/ui/canvas.cpp` | `handleShortcuts`, `moveSelection` |
| Un campo dell'ispettore non accetta un valore | `src/ui/inspector.cpp`, `src/app/edit.cpp` | `parseInteger`, `parseTimes` |
| Il raster non segue o non scorre | `src/ui/raster.cpp` | `moveView`, `showSelected` |
| Disposizione dei pannelli | `src/ui/ui.cpp` | `drawUi` |
| Le finestre Apri e Salva | `src/desktop.cpp` | `askForFile` |
| File, appunti o tasti nel browser | `src/browser.cpp` | `chooseFile`, `readClipboard`, `belongsToBrowser` |

**Distinguere un errore di calcolo da uno di disegno.** Guarda l'ispettore: potenziale e "Spike" vengono dal motore. Se lì il valore è giusto e sul canvas no, il motore è sano.

**Distinguere un errore del programma da uno del circuito.** Chiedi al modello di riferimento, che non condivide codice con il motore:

```
python3 - <<'FINE'
import sys, json
sys.path.insert(0, "tools")
from reference_model import simulate
doc = json.load(open("examples/detector.hxn"))      # il tuo file
trace = simulate(doc, 40)                           # quanti passi
for i, n in enumerate(doc["neurons"]):
    print(f'{n["label"]:>8}', "".join("#" if s[i] else "." for s, v, rho in trace))
FINE
```

Se il raster è uguale a quello dell'app, il programma ha ragione e l'errore è nel circuito. Se è diverso, hai trovato un errore del motore.

---

## 3. Leggere un errore

Regola generale: **conta il primo errore**. Gli altri spesso sono conseguenze.

### Non compila

```
src/app/state.cpp:430:18: error: no matching function for call to
    'apply(hexaxon::AppState&, const hexaxon::Redo&)'
```

Si legge: file, riga, colonna, problema. Qui un'azione è nell'elenco `Action` ma nessuna `apply` la gestisce. È una protezione voluta: il compilatore non lascia dimenticare un'azione.

```
src/app/state.cpp:3:10: fatal error: GLFW/glfw3.h: File o directory non esistente
```

Qui `app` ha provato a usare la libreria delle finestre. Non è un percorso da aggiustare: è la separazione tra strati che funziona. Quel codice va in `main` o in `platform.h`.

Un errore lunghissimo pieno di `std::` di solito nasce da una riga del progetto. Cerca nel testo la prima che contiene `src/`.

### Un test fallisce

```
TEST CASE:  the engine reproduces the golden traces at every step
tests/core/golden_test.cpp:29: FATAL ERROR: REQUIRE( ids == expected.at("spikes")... ) is NOT correct!
  values: REQUIRE( {} == {1, 2} )
  logged: path.string() := .../tests/golden/comparator.json
```

- `TEST CASE` è una frase: dice quale promessa è stata infranta.
- `values` mostra i due lati del confronto. Qui il motore non ha fatto sparare nessuno, mentre dovevano sparare i neuroni 1 e 2.
- `logged` dice in quale caso: il file `comparator`.
- `REQUIRE` interrompe il test, `CHECK` lo lascia continuare.

L'errore introdotto era `u > threshold` al posto di `u >= threshold`: un solo carattere, e sono diventati rossi tutti e quattro i gruppi di test. Per questo si parte da `core`.

A volte `values` mostra `{?} == {?}`: il programma di test non sa stampare quel tipo. Apri la riga indicata e aggiungi temporaneamente un `MESSAGE(...)` con il campo che ti serve.

### Un errore di memoria

Solo `debug` li trova in modo affidabile. In `release` lo stesso errore può sembrare funzionare. Leggere oltre la fine di un vettore dà questo:

```
/usr/include/c++/16/bits/stl_vector.h:1253: ... std::vector<...>::operator[](size_type) ...
TEST CASE:  the engine reproduces the golden traces at every step
... FATAL ERROR: test case CRASHED: SIGABRT - Abort (abnormal termination) signal
```

La prima riga dice **che cosa**: un indice fuori da un `std::vector`. Non dice **dove** nel progetto: per quello serve `gdb`, nel prossimo capitolo.

I controlli di `debug` possono fermare il programma anche così:

| Messaggio | Significato |
|---|---|
| `heap-use-after-free` | si usa un oggetto già distrutto, spesso un riferimento a un vettore che nel frattempo è cresciuto |
| `heap-buffer-overflow` | si legge o scrive oltre un blocco di memoria |
| `runtime error: signed integer overflow` | un intero ha superato il suo massimo |
| `LeakSanitizer: detected memory leaks` | memoria mai liberata, segnalata all'uscita |

In questi rapporti c'è un elenco numerato `#0`, `#1`, `#2`: è la catena di chiamate, dalla più interna. Cerca la prima riga con `src/`.

---

## 4. Gli strumenti

### Un solo test

```
./build/debug/tests/app_tests -ltc                      # elenca i titoli
./build/debug/tests/app_tests -tc="search by label"     # esegue solo quello
./build/debug/tests/core_tests -tc="*golden*"           # tutti quelli che contengono "golden"
```

I programmi sono `core_tests`, `app_tests`, `composed_tests` e `ui_tests`.

### Il debugger

`gdb` ferma il programma dove vuoi e mostra i valori. Per scoprire dove avviene un arresto:

```
gdb --args ./build/debug/tests/core_tests -tc="*golden*"
(gdb) run
(gdb) bt            la catena di chiamate; cerca la prima riga con src/
(gdb) frame 5       salta al livello 5 della catena
(gdb) info locals   le variabili in quel punto
```

Per guardare il motore a un passo preciso, qui il numero 11 di `detector`:

```
gdb --args ./build/debug/tests/app_tests -tc="the reason of a spike*"
(gdb) break hexaxon::Simulator::step if time_ == 11
(gdb) run
(gdb) bt 4
#0  hexaxon::Simulator::step      src/core/simulator.cpp:21
#1  hexaxon::Session::step        src/app/session.cpp:36
#2  seek                          tests/app/session_test.cpp:28
(gdb) print spikes_
{1, 5}
(gdb) print potential_
{0, 0, 9, 0, 5, 0, 0, 0}
```

Si legge così: al passo 10 hanno sparato i neuroni di indice 1 (`osc`) e 5 (`isGe`); `end`, indice 2, è a 9 su 10 e sta per scattare.

Altri comandi utili: `next` esegue una riga, `step` entra nella funzione, `finish` ne esce, `continue` riparte.

All'uscita `gdb` può mostrare un avviso di `LeakSanitizer` che non funziona sotto il debugger: non è un guasto del programma.

Se l'app si è chiusa da sola, senza `gdb`:

```
coredumpctl list hexaxon
coredumpctl gdb hexaxon        # poi: bt
```

### Trovare il commit colpevole

Se prima funzionava e ora no, `git` può cercare da solo. Serve una copia senza modifiche in sospeso:

```
git bisect start
git bisect bad                  # adesso è rotto
git bisect good v1.1            # qui andava
git bisect run sh -c 'cmake --preset release && cmake --build --preset release || exit 125; ctest --preset release'
git bisect reset                # sempre, alla fine
```

`git` dimezza ogni volta l'intervallo e indica il primo commit che fallisce. `125` significa "questo non si compila, salta".

### Tornare indietro

```
git diff nome/file              # guarda che cosa perderesti
git restore nome/file           # scarta le modifiche a un file: non si recuperano
git revert <commit>             # annulla un commit con un commit nuovo
```

`git stash` mette da parte tutto senza perderlo: è la scelta prudente quando non sei sicuro.

---

## 5. Il C++ che serve per leggere questo codice

Non serve conoscere tutto il linguaggio. Questi sono i costrutti che ricorrono.

### `const X&`: guardare senza toccare

```cpp
void drawRaster(const AppState& state, UiState& ui, ActionQueue& actions);
```

`&` vuol dire "l'oggetto originale, non una copia". `const` vuol dire "non lo modifico". Qui la firma racconta tutto: il raster legge lo stato, può cambiare ciò che riguarda la vista e può accodare azioni.

### `std::optional`: un valore, forse

```cpp
std::optional<std::string> findError(const Circuit& circuit);

if (auto error = findError(circuit)) {   // c'è un errore?
    state.message = *error;              // l'asterisco prende il valore
```

Attenzione al verso: per `findError`, *niente* significa che è andato tutto bene.

### `std::variant`: uno tra molti tipi

`Action` può contenere un `AddNeuron`, **oppure** un `Undo`, **oppure** un altro dei tipi elencati. `std::visit` guarda quale c'è e chiama la `apply` con quel tipo. È come un `switch` che non compila se dimentichi un caso.

### Strutture con i nomi dei campi

```cpp
Neuron n{.id = 1, .position = {0, 0}, .label = "a"};
```

I campi non nominati prendono il valore di default scritto nella `struct`.

### Lambda: funzioni al volo

```cpp
changeNeurons(state, [&](Neuron& n) { n.label = action.label; });
```

`[&](Neuron& n) { ... }` è una funzione senza nome passata a un'altra. `[&]` significa che può usare le variabili intorno.

### `std::move`: cedere invece di copiare

```cpp
state.circuit = std::move(circuit);
```

Dopo questa riga il contenuto di `circuit` è passato di mano: quella variabile non va più letta. Usarla per sbaglio dopo è un errore classico.

### `namespace { ... }`

Ciò che sta in un namespace senza nome è privato di quel file. Se cerchi una funzione e la trovi lì, sai che nessun altro file la chiama.

### `std::size_t` e `static_cast`

Gli indici dei vettori sono interi senza segno, gli indici del progetto sono `std::int32_t`. Il compilatore pretende conversioni esplicite, quindi se ne vedono molte: non nascondono nulla.

### File `.h` e `.cpp`

Il `.h` dichiara che cosa esiste, con un commento sul contratto. Il `.cpp` dice come funziona. Per orientarti leggi prima gli `.h`: sono brevi e bastano quasi sempre.

---

## 6. Le funzioni che reggono tutto

Se capisci queste, il resto sono dettagli.

### `advance` — `src/core/simulator.h`

Un neurone, un passo. È la traduzione di `MODEL.md`, e l'unico punto in cui sta la regola. La usano `Simulator::step` e `Session::trace`. **Se la cambi, cambia il modello**: tutte le tracce golden diventano rosse, ed è giusto così.

### `Simulator::step` — `src/core/simulator.cpp`

Tutta la rete, un passo. Le quattro parti sono in quest'ordine per un motivo:

1. stimoli e impulsi si sommano alla riga corrente di `arriving_`;
2. ogni neurone legge la sua casella e decide;
3. la riga si azzera;
4. chi ha sparato scrive nelle righe future.

Se il punto 4 si mescolasse al 2, l'ordine dei neuroni cambierebbe il risultato. Se il 3 venisse dopo il 4, si cancellerebbero spike appena spediti con il ritardo massimo, se il buffer fosse appena sufficiente.

### `compile` — `src/core/network.cpp`

Da id a indici. Il neurone `i` della rete è `circuit.neurons[i]`: **questa corrispondenza regge tutto il programma**. Quando nel codice vedi un `index` è questa posizione, quando vedi un `id` è il numero stabile del file. Scambiarli è l'errore più facile da fare: spesso funziona per caso, perché nei file piccoli `id = indice + 1`.

### `findError` — `src/core/circuit.cpp`

L'unico posto che dice se un circuito è valido. La chiamano la lettura dei file, ogni modifica e l'anteprima dei gesti. Le funzioni dopo di lei danno la validità per scontata e non ricontrollano.

### `change` e `replaceCircuit` — `src/app/state.cpp`

Ogni modifica annullabile passa da `change`: controlla la validità, registra la cronologia, poi chiama `replaceCircuit`. Annulla e ripeti chiamano direttamente `replaceCircuit`, perché non devono registrare.

`replaceCircuit` tiene insieme tutto ciò che dipende dal circuito: numero di revisione, segno "modificato", selezione, simulazione. **Non assegnare mai `state.circuit` da un'altra parte**: la schermata mostrerebbe geometria vecchia e la simulazione userebbe la rete vecchia.

### `Session::step` e `Session::goTo` — `src/app/session.cpp`

`goTo` non salta: ricrea il simulatore e segna un obiettivo. Poi `step`, chiamata più volte, riesegue ripetendo gli impulsi manuali memorizzati. `seeking()` dice se l'obiettivo è ancora lontano.

La storia ha tre memorie con scopi diversi:

| Campo | Contiene | Serve a |
|---|---|---|
| `recent_` | spike ancora in viaggio | illuminare le sinapsi, spiegare le cause |
| `steps_` | spike degli ultimi 10.000 passi circa | raster |
| `snapshots_` | stato completo ogni 100 passi | grafico del potenziale |

### `drawUi` — `src/ui/ui.cpp`

L'ordine dei pannelli conta: l'ispettore viene **prima** del canvas. Così un campo che stai scrivendo si conferma prima che il clic che lo abbandona arrivi al canvas.

### `frame` — `src/main.cpp`

Un fotogramma: eventi, disegno, azioni, simulazione, schermo, finestre file. Se il programma si comporta in modo strano in generale, si parte da qui.

---

## 7. Due percorsi da seguire col dito

Apri i file e segui: è il modo più veloce di prendere confidenza.

### Cambi una soglia da 5 a 6 nell'ispettore

| | Dove | Che cosa succede |
|---|---|---|
| 1 | `src/ui/inspector.cpp`, `integer<SetThreshold>` | scrivi 6 e premi Invio; `parseInteger` lo legge |
| 2 | stesso punto | si accoda `SetThreshold{6}`; nulla è ancora cambiato |
| 3 | `src/main.cpp`, `frame` | finito il disegno, `platform::perform` passa l'azione a `update` |
| 4 | `src/app/state.cpp`, `update` | cancella il vecchio messaggio, chiama la `apply` giusta |
| 5 | `apply` di `SetThreshold` | tramite `changeNeurons` modifica una **copia** del circuito |
| 6 | `change` | `findError` approva, la versione vecchia va nella cronologia |
| 7 | `replaceCircuit` | nuova revisione, ricompila: la rete è diversa, quindi `rewind` |
| 8 | `src/ui/canvas.cpp`, `drawCanvas` | al fotogramma dopo la revisione è nuova, la geometria si ricalcola |

Se al punto 6 il valore non è valido, `change` scrive `state.message` e non cambia nulla: è la fascia rossa in alto.

### Uno spike con ritardo 3

| Passo | `src/core/simulator.cpp`, `Simulator::step` |
|---|---|
| 10 | `advance` risponde "spike"; il peso si somma nella riga che verrà letta al passo 13 |
| 11, 12 | si leggono altre righe, il peso aspetta. Il canvas tiene accesa la sinapsi, usando `Session::sinceSpike` |
| 13 | la riga è quella corrente: il peso entra in `input[i]` e `advance` lo vede |

---

## 8. Le regole che non si vedono

Condizioni che il codice dà per vere. Romperne una provoca guasti lontani da dove hai toccato.

1. **Solo `update`, `tick` e il codice che chiamano cambiano `AppState`.** L'interfaccia riceve lo stato `const`.
2. **Il simulatore riceve solo circuiti validi.** `compile` non controlla.
3. **Indice ≠ id.** Selezione e sinapsi usano id; motore, raster e geometria usano indici. Una sinapsi si riconosce da partenza, arrivo **e ritardo**: due soli id non bastano.
4. **`simulator().spikes()` è in ordine crescente.** Diverse funzioni ci fanno una ricerca binaria.
5. **Ogni cambio di circuito aumenta `state.revision`.** La geometria e le anteprime si ricalcolano solo per questo.
6. **Le sinapsi nuove si aggiungono in fondo.** L'anteprima capisce quali sono nuove dalla posizione.
7. **`core` non usa virgola mobile**, tranne per le coordinate. È ciò che rende i risultati identici ovunque.
8. **`frame` non aspetta mai**, tranne le finestre file sul desktop. Nel browser un'attesa bloccherebbe la scheda.
9. **Gli id non si riusano** finché il circuito resta aperto. Li distribuisce `state.nextId`.
10. **`tests/golden/` ed `examples/` non si modificano per far passare un test.** Se una traccia non torna, il sospettato è il codice.

---

## 9. Cose che sembrano sbagliate e non lo sono

- **Il buffer degli spike ha una riga in più del necessario.** Basterebbe il ritardo massimo, perché la riga corrente viene azzerata prima di spedire gli spike nuovi. Il `+ 1` è un margine: toglierlo non fa fallire nessun test, e non è un buco nei test.
- **Annulla copia tutto il circuito.** È voluto: vedi la decisione 2 in `ARCHITECTURE.md`.
- **Un'altra azione cancella il messaggio d'errore.** `update` lo azzera a ogni azione che non riguarda la camera.
- **`src/lsan_suppressions.cpp` ignora alcune perdite di memoria.** Sono di librerie di sistema; quelle del progetto vengono ancora segnalate.
- **A velocità massima il contatore salta.** Il motore fa molti passi per fotogramma e se ne vede solo l'ultimo.
- **Dopo una pausa lunga la simulazione non recupera.** `tick` limita il tempo trascorso a mezzo secondo.
- **Il `Network` si ricompila anche spostando un neurone.** Il confronto con la rete precedente serve proprio a scoprire che non è cambiato nulla.

---

## 10. Guasti che vengono da fuori

Il codice non cambia, il sistema sì. Su una distribuzione ad aggiornamento continuo sono i guasti più probabili.

### Come riconoscerli

Se `git status` è pulito e prima compilava, prova da zero in una cartella separata, senza toccare quella che hai:

```
git clone . /tmp/hexaxon-prova && cd /tmp/hexaxon-prova
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

Se lì funziona, il problema è la cartella `build/`: è tutta rigenerabile e si può cancellare. Se fallisce anche lì, è cambiato il sistema.

### I casi tipici

| Sintomo | Causa probabile | Rimedio |
|---|---|---|
| Errori in `build/.../_deps/` | compilatore più nuovo di una libreria | aggiornare la versione di quella libreria in `cmake/dependencies.cmake` |
| Avvisi nuovi in `src/` | compilatore più severo | non bloccano la compilazione; leggili, a volte hanno ragione |
| Il configure fallisce scaricando | manca la rete, o il sito non risponde | riprovare; dopo la prima volta non serve più |
| `Could NOT find OpenGL`, o manca un header di sistema | pacchetto di sviluppo rimosso | installare il pacchetto indicato |
| La finestra non si apre, `GLFW error` | driver grafico o sessione | provare `LIBGL_ALWAYS_SOFTWARE=1 ./build/release/hexaxon`: se così va, è il driver |
| "finestra dei file non disponibile" | manca `xdg-desktop-portal` o il suo componente grafico | installarlo; il resto dell'app funziona comunque |
| `emcmake` non trovato | `PATH` | aprire un terminale nuovo |
| La versione web non si compila più | Emscripten aggiornato, e con lui GLFW per il browser | leggere il primo errore; il codice coinvolto è solo `src/browser.cpp` |
| La pagina mostra una versione vecchia | copia conservata dal browser | ricaricare con Ctrl+Maiusc+R |
| La pagina non si avvia se aperta con doppio clic sul file | alcuni browser non caricano WebAssembly da disco; Firefox 162 lo fa | servirla con `python3 -m http.server -d build/web/site` |

### Aggiornare una libreria

1. **Una alla volta**, partendo da test verdi.
2. Cambia `GIT_TAG` in `cmake/dependencies.cmake`.
3. Ricompila e prova `debug`, `release` e `web`.
4. Per ImGui e GLFW apri anche l'app: i test non vedono i pixel.
5. Aggiorna il numero di versione in `ARCHITECTURE.md`.

Le versioni sono fissate apposta: finché non le tocchi, le librerie non cambiano da sole. Fa eccezione GLFW per il browser, che arriva con Emscripten.

---

## 11. Ricette per le modifiche

Prima di tutto: test verdi e un commit pulito. Per un errore, **scrivi prima il test che fallisce**: dimostra che hai capito il guasto, e che dopo è davvero riparato.

### Correggere un errore

1. Riproducilo con il circuito più piccolo possibile.
2. Scrivi un test nel gruppo giusto. Un buon modello è `tests/app/state_test.cpp`: carica un file, manda azioni, controlla lo stato.
3. Guardalo fallire **per il motivo che ti aspetti**.
4. Correggi, e riesegui **tutti** i test.

### Aggiungere un comando

1. Una `struct` in `src/app/state.h`, e il suo nome nell'elenco `Action`.
2. Una `apply` in `src/app/state.cpp`. Se modifica il circuito, deve passare da `change`.
3. Un test in `tests/app/`.
4. Il modo di chiamarlo: `handleShortcuts` in `src/ui/ui.cpp`, `drawMenus` in `src/ui/toolbar.cpp`.
5. Una riga in `SPEC.md`.

`ReverseSelection` è un esempio completo e corto: cercalo con `grep -rn ReverseSelection src`.

### Aggiungere un parametro al neurone

È la modifica che tocca più cose. `refractory` è la traccia da seguire: `grep -rln refractory src tools docs` elenca tutti i posti.

1. `docs/MODEL.md` e `tools/reference_model.py`: prima la definizione.
2. `src/core/circuit.h` e `circuit.cpp`: il campo, il default, l'intervallo valido.
3. `src/core/hxn.cpp`: lettura, scrittura, campi ammessi.
4. `src/core/network.h` e `network.cpp`: il vettore, e la sua compilazione.
5. `src/core/simulator.h`: `advance`.
6. `src/app/session.cpp`: `trace` ed `explain`, se il parametro cambia il potenziale.
7. `src/app/state.*` e `src/ui/inspector.cpp`: l'azione e il campo.
8. Rigenerare le tracce, e **guardare la differenza** prima di accettarla.

Cambia anche il formato dei file, quindi va deciso che fare con quelli già salvati: il numero `version` esiste per questo.

### Cambiare colori, misure o testi

I colori sono in `src/ui/panels.h`, le misure del raster in cima a `src/ui/raster.cpp`, quelle dei neuroni in `src/ui/geometry.h`. I testi stanno dove vengono usati. Cambiando la disposizione dei pannelli i test in `tests/ui/gestures_test.cpp` possono fallire anche se tutto è giusto, perché cliccano in punti precisi: le coordinate sono nella classe `Screen`, in cima al file.

### Cambiare la macchina di Turing o la rete di ordinamento

Si modifica `tests/app/composed.cpp`, non il file `.hxn`. Poi:

```
cmake --build --preset release && ./build/release/tests/compose_examples
ctest --preset release
```

---

## 12. Chiedere aiuto bene

Che tu chieda a una persona o a un assistente, queste informazioni risparmiano la maggior parte delle domande:

1. **Che cosa hai fatto**, passo per passo, e il file `.hxn` se c'entra.
2. **Che cosa ti aspettavi** e **che cosa è successo**.
3. **Il primo errore**, copiato per intero.
4. `git log --oneline -3` e `git status`.
5. L'esito di `ctest --preset debug`.
6. Se prima funzionava, e che cosa è cambiato da allora: il codice o il sistema.

A un assistente conviene far leggere `CLAUDE.md`, che contiene le regole del progetto, e chiedere **prima la causa e poi la correzione**. Diffida di una correzione che:

- modifica un test o una traccia golden per farli passare;
- aggiunge un controllo "per sicurezza" senza spiegare come si arrivi a quel caso;
- tocca molti file per un sintomo solo.
