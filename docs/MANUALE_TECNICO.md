# Manuale tecnico

Come è fatto Hexaxon dentro: i dati, il motore, lo stato, l'interfaccia, e le ragioni delle scelte. È per chi vuole continuare a svilupparlo, anche dopo mesi, senza dover ricostruire tutto dal codice.

Presuppone che tu sappia che cosa fa un neurone di Hexaxon: se no, leggi prima i capitoli 1–3 della [guida](GUIDA.md). Se devi riparare qualcosa, c'è la [guida ai guasti](GUASTI.md), che al capitolo 5 riassume anche il C++ usato qui.

Gli estratti di codice sono presi dai sorgenti; `// ...` indica righe tralasciate.

1. [Il quadro generale](#1-il-quadro-generale)
2. [Che cosa succede in un fotogramma](#2-che-cosa-succede-in-un-fotogramma)
3. [I dati: un circuito, tre forme](#3-i-dati-un-circuito-tre-forme)
4. [Il motore](#4-il-motore)
5. [Lo stato e le azioni](#5-lo-stato-e-le-azioni)
6. [Le modifiche al circuito](#6-le-modifiche-al-circuito)
7. [La sessione: ricordare e tornare indietro](#7-la-sessione-ricordare-e-tornare-indietro)
8. [Il tempo reale](#8-il-tempo-reale)
9. [L'interfaccia](#9-linterfaccia)
10. [La geometria del canvas](#10-la-geometria-del-canvas)
11. [Leggere e scrivere i file](#11-leggere-e-scrivere-i-file)
12. [Desktop e browser](#12-desktop-e-browser)
13. [La compilazione](#13-la-compilazione)
14. [I test](#14-i-test)
15. [I limiti del progetto attuale](#15-i-limiti-del-progetto-attuale)
16. [Aggiungere una funzione, dall'inizio alla fine](#16-aggiungere-una-funzione-dallinizio-alla-fine)

---

## 1. Il quadro generale

Hexaxon è circa 4.400 righe di C++20 divise in tre librerie e un eseguibile:

| Strato | Risponde alla domanda | Non sa niente di |
|---|---|---|
| `core` | che cos'è un circuito e come si calcola? | utente, tempo reale, schermo |
| `app` | che cosa può fare l'utente e come cambia lo stato? | mouse, pixel, finestre |
| `ui` | come si vede e che cosa significa un clic? | finestra del sistema, file aperti |
| `main` e `platform` | come si parla con il sistema operativo o con il browser? | — |

Le dipendenze vanno solo verso il basso: `ui` usa `app`, `app` usa `core`, mai il contrario. Se scrivi una funzione e non sai dove metterla, chiediti qual è lo strato **più basso** che ha tutto ciò che le serve.

Tre idee spiegano quasi tutte le scelte:

1. **Un solo stato, un solo punto in cui cambia.** Tutto ciò che il programma sa sta in `AppState`. L'interfaccia lo legge e chiede modifiche con delle `Action`; la funzione `update` le applica.
2. **Ciò che si disegna è separato da ciò che si calcola.** `Circuit` è il disegno, `Network` è il calcolo, e una funzione porta dal primo al secondo.
3. **Meglio ricalcolare che tenere sincronizzato.** Annulla copia il circuito intero, una modifica ricompila tutta la rete, tornare indietro riesegue da zero. Si spreca un po' di lavoro e in cambio sparisce un'intera categoria di errori.

### I file

| File | Contenuto |
|---|---|
| `src/core/hex.h` | coordinate esagonali, conversione in coordinate piane |
| `src/core/circuit.h` | `Neuron`, `Synapse`, `Circuit`, e la validazione `findError` |
| `src/core/hxn.h` | lettura e scrittura dei file `.hxn` |
| `src/core/network.h` | `Network` e `compile` |
| `src/core/simulator.h` | `advance` e `Simulator` |
| `src/app/edit.h` | le modifiche al circuito come funzioni pure |
| `src/app/history.h` | annulla e ripeti |
| `src/app/session.h` | simulazione con memoria: raster, ritorno a un passo, cause |
| `src/app/camera.h` | spostamento e ingrandimento della vista |
| `src/app/state.h` | `AppState`, tutte le `Action`, `update`, `tick` |
| `src/ui/ui.h` | `UiState` e `drawUi` |
| `src/ui/geometry.h` | forma di neuroni e sinapsi, e che cosa c'è sotto un punto |
| `src/ui/gestures.cpp` | dal mouse alle azioni, e le anteprime |
| `src/ui/canvas.cpp`, `src/ui/circuit_view.cpp` | area di disegno, e disegno del circuito |
| `src/ui/toolbar.cpp`, `src/ui/inspector.cpp`, `src/ui/raster.cpp` | gli altri pannelli |
| `src/main.cpp` | avvio e fotogramma |
| `src/platform.h` | ciò che cambia tra desktop e browser |

---

## 2. Che cosa succede in un fotogramma

Il programma è un ciclo che chiama `frame()` a ogni aggiornamento dello schermo. Il cuore, in `src/main.cpp`, è questo:

```cpp
    hexaxon::ActionQueue actions = platform::answers();
    hexaxon::drawUi(state, ui, actions);
    for (const hexaxon::Action& action : actions) {
        platform::perform(state, action);
    }
    hexaxon::tick(state, ImGui::GetIO().DeltaTime);
```

1. **`answers`** consegna ciò che è arrivato da fuori, per esempio il file scelto in una finestra di sistema.
2. **`drawUi`** disegna tutto leggendo lo stato, che riceve `const`, e aggiunge alla coda ciò che l'utente ha chiesto.
3. **`perform`** passa ogni azione a `update`, che cambia lo stato.
4. **`tick`** fa avanzare la simulazione del tempo trascorso.

Poi il disegno va alla scheda grafica, e si gestiscono le richieste che riguardano il sistema: finestre dei file, chiusura, titolo.

Disegno e modifica non si mescolano mai. Durante `drawUi` lo stato è fermo, quindi tutti i pannelli vedono la stessa situazione. Il prezzo è che una modifica compare al fotogramma successivo, dopo circa un sessantesimo di secondo.

`frame()` non aspetta nulla. È un requisito del browser, dove il ciclo appartiene alla pagina e una funzione che attende bloccherebbe la scheda.

---

## 3. I dati: un circuito, tre forme

La stessa rete esiste in tre forme, ognuna adatta a un lavoro:

```
Circuit ──compile()──► Network        per calcolare
   └─────shapeOf()───► CircuitShape   per disegnare e per capire i clic
```

`Circuit` è l'originale. Le altre due si ricavano da lui e non si modificano mai: quando cambia, si rifanno.

### `Circuit`: ciò che si disegna e si salva

```cpp
struct Circuit {
    std::vector<Neuron> neurons;
    std::vector<Synapse> synapses;

    bool operator==(const Circuit&) const = default;
};
```

È un **tipo valore**: due vettori, nessun puntatore. Si copia, si confronta con `==`, si mette in un `std::optional`. Annulla, anteprime e segno "modificato" si basano su questo.

Le sinapsi indicano i neuroni con l'`id`. Un `Circuit` può anche essere sbagliato, per esempio con due neuroni nello stesso posto: chi lo costruisce non controlla nulla. Il controllo è uno solo, `findError`, che restituisce il primo problema come testo da mostrare, oppure niente.

### Id e indici

È la distinzione più importante di tutto il codice.

| | Id | Indice |
|---|---|---|
| Che cos'è | numero assegnato alla creazione | posizione in `circuit.neurons` |
| Cambia? | mai, e non si riusa finché il file resta aperto | sì, se si elimina un neurone precedente |
| Lo usano | file, sinapsi, selezione, azioni | `Network`, `Simulator`, `Session`, `CircuitShape`, raster |

L'id serve a ciò che **dura**, l'indice a ciò che si calcola **adesso** e deve essere veloce. In `fsm`, `locked` ha id 3 e indice 2.

Vale sempre che il neurone `i` della `Network` e della `CircuitShape` è `circuit.neurons[i]`. Per passare dall'indice all'id basta quindi `circuit.neurons[i].id`.

### `Network`: ciò che si calcola

`compile` toglie etichette, posizioni e id, e organizza il resto in vettori paralleli: `threshold[i]`, `refractory[i]` e `leak[i]` descrivono il neurone `i`. È lo schema *struct of arrays*: il motore scorre memoria contigua che contiene solo numeri utili.

Le sinapsi sono ordinate per neurone di partenza, poi di arrivo, poi per ritardo, e `firstSynapse` dice dove cominciano quelle di ciascuno. Ecco `fsm`, con gli indici `coin` 0, `coinT` 1, `locked` 2, `unlocked` 3, `pushT` 4, `push` 5:

```
posizione      0   1   2   3   4   5   6   7   8   9
partenza       0   1   1   2   2   3   3   4   4   5
target         1   2   3   1   2   3   4   2   3   4
weight         1  -2   1   1   1   1   1   1  -2   1

firstSynapse   0   1   3   5   7   9   10
```

Le sinapsi di `coinT`, indice 1, vanno da `firstSynapse[1]` = 1 fino a `firstSynapse[2]` = 3 escluso: sono le posizioni 1 e 2, cioè −2 verso `locked` e +1 verso `unlocked`. La riga "partenza" è solo per leggere lo schema: nel codice non c'è, perché si ricava da `firstSynapse`, che ha un elemento in più dei neuroni per dare una fine anche all'ultimo.

`compile` costruisce `firstSynapse` in due passate: prima conta le sinapsi di ogni neurone nella casella successiva alla sua, poi somma le caselle una dopo l'altra. I conteggi diventano così posizioni di inizio.

Anche `Network` si confronta con `==`. Questo decide se una modifica fa ripartire la simulazione, come si vede nel capitolo 5.

### `CircuitShape`: ciò che si vede

Centri dei neuroni e curve delle sinapsi, in passi di griglia. Dipende solo dal circuito, non dalla camera: ingrandire non la ricalcola. Il capitolo 10 la descrive.

---

## 4. Il motore

Sta in `src/core/simulator.h` e `src/core/simulator.cpp`. È la parte più importante e una delle più corte.

### Un neurone: `advance`

```cpp
inline NeuronStep advance(std::int32_t threshold, std::int32_t refractory, std::int32_t leak,
                          std::int64_t input, std::int32_t& potential, std::int32_t& remaining) {
    if (remaining > 0) {
        --remaining;
        return {};
    }
    const std::int64_t kept = std::max(0, potential - leak);
    const std::int64_t u = std::max<std::int64_t>(0, kept + input);
    if (u >= threshold) {
        potential = 0;
        remaining = refractory;
        return {true, u};
    }
    potential = static_cast<std::int32_t>(u);
    return {false, u};
}
```

Riceve parametri, ingresso e stato di un neurone; aggiorna lo stato e dice se ha sparato. Tutta la regola di `MODEL.md` sta qui.

Restituisce anche `u`, il potenziale raggiunto prima dell'azzeramento. Il motore non lo usa: serve al grafico, che altrimenti mostrerebbe 0 proprio nel momento dello spike.

Potenziale e refrattarietà stanno in 32 bit, perché il primo resta sotto la soglia e la seconda ha un massimo di un milione. L'ingresso è a 64, perché somma molti pesi.

### Gli spike in viaggio

Il motore non tiene un elenco di spike in volo. Tiene, per ogni passo futuro e ogni neurone, **la somma dei pesi che arriveranno**. È corretto perché il modello somma comunque tutti gli ingressi di un passo prima di decidere.

La tabella `arriving_` ha una riga per passo e una colonna per neurone. Le righe sono `slots_`, cioè il ritardo massimo più uno, e si riusano in cerchio: il passo `t` usa la riga `t % slots_`.

Con ritardo massimo 3 le righe sono 4. Un neurone che spara al passo 10 ha riga corrente 10 % 4 = 2:

| Ritardo | Arriva al passo | Riga |
|---|---|---|
| 1 | 11 | 3 |
| 2 | 12 | 0 |
| 3 | 13 | 1 |

La memoria occupata è neuroni × (ritardo massimo + 1) × 8 byte. Con 10.000 neuroni e un ritardo massimo di 1.000 sono circa 80 MB, anche se quel ritardo lo ha una sinapsi sola.

### Un passo: `Simulator::step`

**1. Impulsi.** Gli stimoli del passo corrente si aggiungono agli impulsi manuali, si tolgono i doppioni e ognuno somma la soglia all'ingresso del suo neurone. Gli stimoli sono ordinati per tempo, quindi basta un indice che avanza, `nextPulse_`: non si cercano mai.

**2. Decisione.** Per ogni neurone si chiama `advance`, e chi spara finisce in `spikes_`. L'elenco è in ordine crescente di indice senza bisogno di ordinarlo, e altre parti del codice ci fanno affidamento con ricerche binarie.

**3. Pulizia.** La riga corrente torna a zero, pronta per il futuro.

**4. Spedizione.** Solo per chi ha sparato:

```cpp
    for (const std::int32_t spike : spikes_) {
        const auto from = static_cast<std::size_t>(spike);
        for (std::size_t k = network_.firstSynapse[from]; k < network_.firstSynapse[from + 1]; ++k) {
            std::size_t arrival = slot + static_cast<std::size_t>(network_.delay[k]);
            if (arrival >= slots_) arrival -= slots_;
            arriving_[arrival * count + static_cast<std::size_t>(network_.target[k])] +=
                network_.weight[k];
        }
    }
```

Decisione e spedizione sono due cicli distinti. Il ritardo minimo è 1, quindi nessuno spike può influenzare il passo in cui nasce, e l'ordine in cui si visitano i neuroni non conta. È la base del determinismo, e lascia aperta la strada a un motore parallelo.

### Quanto costa

Un passo costa un'operazione per ogni neurone, più una per ogni sinapsi di chi ha sparato. Con 10.000 neuroni e 100.000 sinapsi il benchmark misura circa 6.500 passi al secondo su questo computer. La soglia sotto cui il test fallisce è 1.000.

---

## 5. Lo stato e le azioni

### `AppState`

Una `struct` con tutto ciò che il programma sa, in `src/app/state.h`:

| Gruppo | Campi |
|---|---|
| Documento | `circuit`, `revision`, `selection`, `history`, `placing`, `nextId` |
| File | `path`, `saved`, `modified` |
| Richieste e domande | `message`, `leaving`, `opening`, `dialog`, `quit` |
| Simulazione | `session`, `running`, `speed`, `pendingSteps` |
| Vista | `camera`, `autoFit`, `fittedSize` |

Alcuni meritano una spiegazione:

- **`revision`** aumenta a ogni cambio del circuito. Chi conserva qualcosa di derivato, come la geometria, confronta il numero invece del circuito.
- **`saved`** è una copia del circuito com'è nel file. `modified` è il confronto tra i due: se annulli fino a tornare alla versione salvata, il segno "modificato" sparisce da solo.
- **`placing`** è il pezzo incollato che segue il cursore. Non fa ancora parte del circuito.
- **`pendingSteps`** è la frazione di passo già trascorsa. Serve solo a tenere il tempo: il disegno cambia da un passo all'altro, non nel mezzo.

### `Action`

Un'azione è una piccola `struct` che dice che cosa vuole l'utente, con i dati necessari:

```cpp
struct AddNeuron { Hex position; bool connect; };
struct SetThreshold { std::int32_t value; };
struct Undo {};
```

Sono 47, riunite in un `std::variant` che si chiama `Action`. Il nome descrive l'**intenzione**, non il gesto: `DeleteSelection`, non "premuto Canc". Così menu, scorciatoie e test usano la stessa azione.

### `update`

```cpp
void update(AppState& state, const Action& action) {
    std::visit(
        [&]<typename T>(const T& a) {
            // An error stays visible until the user does something else.
            if constexpr (!kMovesCamera<T>) state.message.clear();
            apply(state, a);
        },
        action);
}
```

Per ogni tipo di azione esiste una funzione `apply`, e `std::visit` chiama quella giusta. Se aggiungi un'azione all'elenco e dimentichi la sua `apply`, il programma non compila.

Sono quasi tutte brevissime, perché il lavoro sta in poche funzioni comuni.

### La strada di ogni modifica

```
apply ──► costruisce il circuito nuovo ──► change ──► replaceCircuit
                                             │
                                             └─ non valido: messaggio, nessun effetto
```

`change` è la porta d'ingresso delle modifiche annullabili:

```cpp
bool change(AppState& state, Circuit circuit) {
    if (auto error = findError(circuit)) {
        state.message = *error;
        return false;
    }
    if (circuit == state.circuit) return true;
    state.history.record(state.circuit);
    replaceCircuit(state, std::move(circuit));
    return true;
}
```

Riceve il circuito **già modificato** e decide se accettarlo. Nessuna `apply` deve quindi controllare la validità o disfare un lavoro a metà: se il risultato non va bene, lo stato non è mai stato toccato.

`replaceCircuit` mette il nuovo circuito al suo posto e aggiorna tutto ciò che ne dipende:

```cpp
void replaceCircuit(AppState& state, Circuit circuit) {
    state.circuit = std::move(circuit);
    ++state.revision;
    state.modified = state.circuit != state.saved;
    state.selection = restricted(state.selection, state.circuit);
    state.autoFit = false;
    Network network = compile(state.circuit);
    if (network != state.session.simulator().network()) rewind(state, std::move(network));
}
```

Le ultime due righe realizzano una regola della specifica senza casi particolari: se spostare o rinominare un neurone produce la stessa `Network`, la simulazione prosegue. Non c'è un elenco di modifiche "innocue" da tenere aggiornato.

Annulla e ripeti chiamano `replaceCircuit` direttamente, perché scambiano versioni già valide e non devono registrarne altre.

### Annulla

`History` ha due pile di circuiti, passato e futuro. Annullare sposta il circuito attuale nel futuro e prende l'ultimo del passato; una modifica nuova svuota il futuro. Le copie sono al massimo 100.

Un trascinamento o un valore digitato sono **un solo** annulla perché l'interfaccia emette una sola azione, alla fine del gesto.

### Chiedere qualcosa al sistema

`app` non può aprire una finestra dei file, perché non conosce il sistema. Allora la **chiede**, scrivendola nello stato:

1. `Save` senza un nome imposta `state.dialog = FileDialog::Save`.
2. `main` lo vede a fine fotogramma e chiama `platform::showFileDialog`.
3. La risposta torna come azione: `SaveFile` con il percorso, oppure `CloseDialog`.

Lo stesso schema regge la domanda "Salvare le modifiche?". `Leave` controlla se ci sono modifiche: se sì, imposta `state.leaving` e l'interfaccia mostra la domanda. Le risposte sono `Save`, `DiscardChanges` e `StayHere`. Se si sceglie di salvare, `write` completa il salvataggio e poi riprende l'operazione lasciata in sospeso.

Il vantaggio è che un test può percorrere tutto questo senza aprire niente.

---

## 6. Le modifiche al circuito

In `src/app/edit.h` ogni modifica è una **funzione pura**: riceve un circuito, ne restituisce uno nuovo, non tocca altro.

```cpp
Circuit withNeuron(const Circuit& circuit, std::int32_t id, Hex position, bool connect);
Circuit withMove(const Circuit& circuit, const Selection& selection, Hex offset, bool connect);
```

Non controllano la validità: lo fa `change`.

### Perché l'anteprima non può sbagliare

Mentre trascini, `previewOf` in `src/ui/gestures.cpp` chiama `withMove` e disegna il risultato. Al rilascio, `apply` di `MoveSelection` chiama **la stessa** `withMove`. Anteprima e realtà non possono divergere, perché sono lo stesso calcolo. Se il risultato non è valido, l'anteprima è rossa, con lo stesso `findError` che poi lo rifiuterebbe.

Durante uno spostamento non si disegna una copia: si disegna il circuito vero con la **geometria dell'anteprima**. `shapeToDraw` sceglie quale `CircuitShape` usare, e `drawCircuit` la riceve come parametro, senza sapere che un gesto è in corso. Le sinapsi che devono ancora nascere sono escluse da quella geometria e si disegnano tratteggiate.

C'è un dettaglio delicato: nel fotogramma del rilascio il disegno avviene **prima** che l'azione sia applicata, e il neurone lampeggerebbe nel vecchio posto. Per questo `handleGestures` lascia in `ui.shape` la geometria dell'anteprima e azzera `shapeRevision`, così al fotogramma dopo si ricalcola quella vera.

L'anteprima si conserva finché non cambiano posizione, selezione, circuito o Ctrl: con reti grandi rifarla a ogni fotogramma costerebbe troppo.

### I contatti automatici

`newContacts(before, after)` confronta il circuito prima e dopo un gesto e dice quali sinapsi devono nascere. Per ogni neurone nuovo o spostato guarda le sei posizioni vicine e salta:

- quelle vuote;
- le coppie già collegate, in qualunque verso;
- le coppie che erano già vicine prima del gesto.

L'ultima condizione conta quando si sposta un gruppo intero: i suoi neuroni restano vicini tra loro, ma non sono contatti nuovi. Se avevi eliminato una sinapsi tra due vicini, spostarli insieme non la fa ricomparire.

Il verso va dall'id minore al maggiore. Gli id crescono sempre, quindi è l'ordine in cui i neuroni sono stati creati: la posizione non conta.

### Incollare, duplicare, inserire

Le tre operazioni differiscono solo per la provenienza del pezzo: appunti, selezione o file. Poi il percorso è lo stesso:

1. `centered` sposta il pezzo in modo che il suo centro sia nell'origine;
2. il pezzo resta in `state.placing` e segue il cursore;
3. al clic, `withPiece` lo aggiunge assegnando **id nuovi** e traducendo le sinapsi interne.

`withPiece` crea contatti tra il pezzo e il resto del circuito, ma non dentro il pezzo, che deve restare com'era.

### Riconoscere una sinapsi

Una sinapsi non ha un id: la individua `SynapseKey`, cioè partenza, arrivo e ritardo, che `keyOf` ricava. La selezione contiene queste chiavi. Quindi cambiare il ritardo, o il verso, cambia la chiave: `changeSynapses` e `ReverseSelection` aggiornano la selezione insieme al circuito. Un annulla invece deseleziona la sinapsi, perché quella chiave non esiste più.

`SelectParallel` seleziona tutte le sinapsi da un neurone a un altro: serve per i ponti che ne disegnano più di una.

---

## 7. La sessione: ricordare e tornare indietro

`Simulator` sa solo andare avanti. `Session`, in `src/app/session.h`, gli sta attorno e aggiunge la memoria.

### Che cosa ricorda

| Campo | Contiene | Serve a |
|---|---|---|
| `recent_` | gli spike degli ultimi passi, quanti il ritardo massimo più uno | illuminare neuroni e sinapsi, spiegare le cause |
| `steps_` | gli spike degli ultimi 10.000 passi, più un margine | raster |
| `snapshots_` | potenziali e refrattarietà di tutti, ogni 100 passi | punto di partenza per il grafico |
| `impulses_` | gli impulsi manuali, passo per passo | rifare la stessa simulazione |
| `potentialBefore_` | i potenziali prima dell'ultimo passo | "Perché ha sparato" |

Gli spike sono pochi e si conservano. I potenziali di tutti i neuroni a ogni passo sarebbero troppi, quindi si ricalcolano quando servono. Per le reti enormi c'è anche un tetto di 20 milioni di spike memorizzati, circa 80 MB, oltre il quale si dimenticano i passi più vecchi.

### Tornare a un passo

```cpp
void Session::goTo(std::int64_t step) {
    target_ = step;
    if (step >= lastStep()) return;
    simulator_ = Simulator(simulator_.network());
    for (auto& spikes : recent_) spikes.clear();
    potentialBefore_ = simulator_.potential();
}
```

Se la destinazione è nel passato, si ricomincia da zero con la stessa rete. `goTo` però non calcola: segna solo l'obiettivo. Finché `seeking()` è vero, chi usa la sessione chiama `step()`, che ripete anche gli impulsi manuali registrati. Il lavoro si può così dividere su più fotogrammi.

Poiché il modello è deterministico, il risultato è identico alla prima volta. Il raster già noto **resta**: `steps_` cresce solo quando si calcola un passo mai visto. Per questo i passi successivi a quello scelto restano visibili, attenuati.

### Gli impulsi manuali

Un impulso dato dopo essere tornati indietro cambia il futuro. `pulse` cancella quindi ciò che si sapeva da quel passo in poi: spike, copie dello stato e impulsi successivi.

`impulseWaiting` dice se c'è un impulso al prossimo passo. Lo leggono il canvas, per l'anello, e l'ispettore: nessuno dei due lo memorizza.

### Il grafico del potenziale

`trace` ricostruisce il potenziale di **un solo** neurone:

1. parte dall'ultima copia dello stato prima dell'intervallo richiesto;
2. raccoglie le sinapsi in arrivo su quel neurone;
3. a ogni passo guarda in `steps_` chi aveva sparato `d` passi prima, somma i pesi e chiama `advance`.

Non serve simulare la rete, perché gli spike degli altri sono già noti. E poiché usa la stessa `advance` del motore, il grafico non può raccontare una storia diversa.

### Le cause

`explain` fa lo stesso ragionamento per l'ultimo passo, ma conserva i singoli termini: potenziale rimasto, stimolo, e ogni spike arrivato con provenienza e peso. La loro somma è il totale mostrato nell'ispettore.

---

## 8. Il tempo reale

`tick`, in `src/app/state.cpp`, trasforma i secondi in passi:

```cpp
    state.pendingSteps += std::min(seconds, 0.5) * state.speed;
    while (state.pendingSteps >= 1) {
        state.session.step();
        state.pendingSteps -= 1;
        if (Clock::now() >= deadline) {
            // Too slow for this speed: drop the backlog instead of chasing it.
            state.pendingSteps -= std::floor(state.pendingSteps);
        }
    }
```

A 10 passi al secondo e 60 fotogrammi, ogni fotogramma aggiunge circa 0,17: un passo ogni sei fotogrammi.

Due protezioni:

- **`std::min(seconds, 0.5)`**: dopo una lunga attesa, per esempio con una finestra dei file aperta, non si recuperano tutti i passi persi.
- **La scadenza di 8 millisecondi**: se il calcolo non regge la velocità scelta, l'arretrato si butta. Senza, ogni fotogramma lento ne renderebbe più lento il successivo, fino a bloccare la finestra.

A velocità massima si fanno passi finché non scade il tempo. Se la sessione sta tornando a un passo, `tick` completa prima quello.

Il tempo reale influenza **quando** si calcola un passo, mai il suo risultato.

---

## 9. L'interfaccia

### Come ragiona ImGui

Nelle librerie tradizionali si crea un pulsante, lo si conserva e lo si aggiorna. In ImGui non esiste un oggetto pulsante: a ogni fotogramma si chiama una funzione che lo disegna e dice se è stato premuto.

```cpp
    if (button("Azzera", false, buttonWidth)) actions.push_back(Reset{});
```

Non c'è quindi nulla da tenere aggiornato: l'interfaccia è una funzione dello stato. È il motivo per cui l'architettura del capitolo 5 le si adatta bene.

### La forma di ogni pannello

```cpp
void drawToolbar(const AppState& state, UiState& ui, ActionQueue& actions);
void drawCanvas(const AppState& state, UiState& ui, ActionQueue& actions);
void drawRaster(const AppState& state, UiState& ui, ActionQueue& actions);
void drawInspector(const AppState& state, UiState& ui, ActionQueue& actions);
```

I tre parametri dicono tutto: stato in sola lettura, memoria privata dell'interfaccia, richieste in uscita.

**`UiState`** contiene ciò che riguarda solo l'interfaccia: gesto in corso, testo che si sta scrivendo, posizione del raster, font, geometria calcolata. Per decidere dove mettere un dato nuovo: se perderlo cambierebbe il lavoro dell'utente, va in `AppState`; se è solo un gesto a metà, in `UiState`.

`drawUi` divide la finestra e chiama i pannelli. L'ispettore viene **prima** del canvas: se stai scrivendo un valore e clicchi sul canvas, il campo si conferma prima che il clic cambi la selezione, altrimenti il valore finirebbe sul neurone sbagliato.

### Il canvas

`drawCanvas` procede in quest'ordine:

1. ricalcola la geometria, se `revision` è cambiata;
2. crea un pulsante invisibile grande quanto l'area, che dice se il mouse è lì;
3. gestisce camera e gesti;
4. disegna griglia, circuito, gesto in corso, modalità corrente (`currentMode`), messaggio e campo di ricerca.

**Tre sistemi di coordinate.** Griglia (`Hex`, interi), piano (`Point`, in passi di griglia) e schermo (pixel). `toPlane` porta dalla griglia al piano, `nearestHex` fa il contrario. `Camera` ha un centro e una scala in pixel per passo; `View` aggiunge la posizione dell'area nella finestra. Per ingrandire verso il cursore, `zoomed` calcola quale punto del piano sta sotto il mouse e sposta il centro in modo che ci resti.

### I gesti

Un gesto occupa molti fotogrammi, quindi serve ricordare a che punto si è. `Gesture` è una piccola macchina a stati:

```
None ──premi──► Press ──sposti di 4 pixel──► Move     dal corpo di un neurone
                  │                          Connect  dal bordo
                  │                          Area     dal vuoto
                  │                          Ignored  da una sinapsi
                  └──rilasci──► clic: seleziona

None ──doppio clic nel vuoto──────► Create
None ──doppio clic su un neurone──► Ignored   dopo aver chiesto l'impulso
```

Al rilascio, `release` traduce il gesto in una sola azione. Finché non rilasci, lo stato non cambia: `drawGesture` mostra soltanto l'anteprima. Rilasciare fuori dal canvas annulla, tranne per il rettangolo di selezione.

Con `UiState::drawing`, la modalità Disegna, il doppio clic non ha un significato proprio: un clic su un punto libero diventa `Create` al rilascio. `createsAt` decide se il punto è libero, sia per il clic sia per l'anteprima che segue il mouse.

Un pezzo da posare non segue questa strada: finché `state.placing` è presente, un clic significa sempre "posa qui".

### Il disegno del circuito

`CircuitView` disegna a strati: prima le sinapsi, poi le scritte delle curve, poi i neuroni.

Ciò che è fuori vista si salta. Sotto una certa scala, o con più di 5.000 sinapsi visibili, le sinapsi diventano linee semplici e non si illuminano.

Che cosa è illuminato non è memorizzato. `Session::sinceSpike` dice quanti passi fa ha sparato ogni neurone: zero significa che spara adesso, e una sinapsi è accesa se il numero è minore del suo ritardo. I colori accesi sono `kFired`, `kExcitesLit` e `kInhibitsLit` in `src/ui/panels.h`.

### Il raster

A ogni fotogramma `observed` decide quali righe mostrare. La vista segue la simulazione quando avanza, ma se scorri a mano resta dove l'hai messa finché il passo non cambia: se ne occupa `rasterFollowed`, che ricorda l'ultimo passo seguito.

### L'ispettore

`common` legge un campo da tutti gli elementi selezionati e restituisce il valore se è uguale per tutti, altrimenti niente, e il campo mostra "vari". Mentre scrivi, il testo sta in `UiState::editedText`. L'azione parte solo alla conferma, con Invio o lasciando il campo. `drawList` elenca le sinapsi selezionate quando hanno tutte gli stessi estremi.

---

## 10. La geometria del canvas

`src/ui/geometry.h` contiene funzioni pure che non disegnano. `shapeOf` calcola tutte le forme, `hitTest` dice che cosa c'è sotto un punto.

### Coordinate esagonali

Due coordinate, `q` lungo la riga e `r` verso il basso. Nel piano:

```cpp
Point toPlane(Hex hex) {
    return {hex.q + hex.r / 2.0, hex.r * std::numbers::sqrt3 / 2.0};
}
```

Ogni riga è spostata di mezzo passo rispetto alla precedente, e così ogni punto ha sei vicini a distanza 1.

Il contrario, `nearestHex`, è meno ovvio: arrotondare `q` e `r` separatamente a volte sceglie l'esagono sbagliato. Si aggiunge una terza coordinata `s = −q − r`, si arrotondano tutte e tre, e quella con l'errore maggiore si ricalcola dalle altre due.

### Da quale lato esce una sinapsi

I sei lati sono numerati come `kNeighbours`: 0 è est, poi in senso orario. `sideTowards` sceglie il lato più rivolto verso il bersaglio, confrontando prodotti scalari **tra interi**: quando due lati sono equivalenti lo sono esattamente, e la scelta non dipende dagli arrotondamenti. Nei pareggi preferisce i lati più ripidi, poi quelli di destra.

### Le curve

Quasi ogni sinapsi è una curva di Bézier cubica: parte perpendicolare al lato di uscita e arriva perpendicolare a quello di ingresso. Ci sono tre casi:

- **contatto**, tra vicini: un segmento, disegnato come ponte;
- **curva**, tra neuroni lontani;
- **ciclo**, da un neurone a sé stesso: esce da un lato ed entra in quello accanto. Si calcola per ultimo, per scegliere due lati liberi. È l'eccezione: un arco di cerchio di 240 gradi, perché una sola Bézier così piegata si deforma. Il centro `loopCenter` è scelto in modo che la freccia sia perpendicolare al lato; la grandezza si regola con `kLoopInset`.

Se tra due neuroni ci sono più sinapsi, si spostano ciascuna alla propria destra, come le corsie di una strada. `lanes` dice quante corsie ci sono in tutto, nei due versi, e `laneHalfWidth` quanto spazio ha ognuna. Più di due curve si aprono a ventaglio (`kFanSpacing`), e `labelAt` alterna la posizione delle scritte perché non si coprano.

Più di `kMaxParallel` ponti nello stesso verso, o cicli sullo stesso neurone, diventano una forma sola: `merged` elenca le sinapsi che contiene. Per questo `CircuitShape::synapses` può avere meno elementi di `Circuit::synapses`, e l'indice giusto è sempre `SynapseShape::synapse`, non la posizione.

La curva si ferma poco prima del bersaglio, per lasciare spazio alla freccia. `pointAlong` percorre la curva per **lunghezza** e non per parametro, così metà percorso, dove sta la scritta, è davvero a metà.

### Che cosa c'è sotto il mouse

`hitTest` guarda prima i neuroni, poi le sinapsi, poi una striscia attorno ai neuroni. Un neurone ha due zone: il corpo, fino a metà tra il centro e il lato, che serve a spostare, e il bordo, che serve a collegare e comprende la striscia esterna. La striscia viene per ultima perché le sinapsi partono proprio da lì e devono restare facili da selezionare. Mentre si collega contano solo i neuroni, quindi si usa `hitNeuron`. Per le sinapsi vince la più vicina entro 6 pixel; un rettangolo di ingombro scarta subito quelle lontane.

---

## 11. Leggere e scrivere i file

`src/core/hxn.cpp` è l'unico file che conosce il JSON.

**Lettura.** `parseHxn` lavora in tre tappe: il testo è JSON? ha la struttura prevista? il circuito è valido? L'ultima è sempre `findError`. La classe `Fields` legge i campi di un oggetto e ricorda **solo il primo errore**: dopo, ogni altra lettura non fa nulla. Il codice può così elencare i campi in sequenza senza un controllo dopo ogni riga.

Il numero di versione si controlla prima dei campi, perché una versione futura potrebbe averne di diversi, e il messaggio giusto è "versione sconosciuta", non "campo sconosciuto".

**Scrittura.** `formatHxn` compone il testo a mano invece di usare la libreria, per avere un elemento per riga e sempre lo stesso ordine. I file si confrontano bene con `git diff`.

**Sicurezza.** `writeHxn` scrive un file temporaneo accanto a quello vero e poi lo rinomina. Se il disco si riempie a metà, il file precedente è intatto.

**Appunti.** Copiare usa `formatHxn`, incollare `parseHxn`: non esiste un secondo formato.

---

## 12. Desktop e browser

`src/platform.h` elenca ciò che `main` chiede al sistema. `src/desktop.cpp` e `src/browser.cpp` lo realizzano, e ogni compilazione ne include uno solo: non servono classi astratte né condizioni sparse nel codice.

| Funzione | Desktop | Browser |
|---|---|---|
| `prepareWindow` | chiede OpenGL 3.0 | chiede WebGL 2 |
| `showFileDialog` | apre la finestra e aspetta | apre la scelta del file e torna subito |
| `answers` | restituisce la risposta | restituisce ciò che è arrivato nel frattempo |
| `perform` | chiama `update` | chiama `update`, e se è un salvataggio scarica il file |
| `present` | mostra il fotogramma | niente: ci pensa il browser |
| `run` | un ciclo `while` | affida `frame` alla pagina, e non ritorna |

La differenza vera è che nel browser **tutto è asincrono**. L'architettura lo assorbe perché le risposte arrivano comunque come azioni, in un fotogramma qualunque.

I file nel browser passano da una memoria della pagina, `/files`. Quando ne scegli uno, il codice JavaScript lo copia lì e chiama `hexaxonFileChosen`, che accoda `OpenFile`. Da quel punto in poi il programma non sa di essere in un browser. Le funzioni JavaScript sono dentro `browser.cpp`, nei blocchi `EM_JS`.

`belongsToBrowser` lascia al browser le scorciatoie che gli spettano, come F5 o Ctrl+T. **Se aggiungi una scorciatoia con Ctrl, la sua lettera va messa anche in `kOurs`**, altrimenti sul web non arriva all'app.

---

## 13. La compilazione

`CMakeLists.txt` definisce i bersagli:

```
core ◄── app ◄── ui ◄── hexaxon
                 │         │
               imgui     imgui_glfw_opengl3, e nfd sul desktop
```

`core` e `app` non sono collegati a ImGui, quindi includerlo lì è un errore di compilazione. È così che la regola degli strati si fa rispettare da sola.

- **Le librerie** sono in `cmake/dependencies.cmake`, a versione fissa, scaricate al primo configure.
- **I font** diventano codice C durante la compilazione: un piccolo programma, `font_to_c`, li trasforma in un vettore di byte. L'eseguibile non deve quindi cercare file accanto a sé.
- **I preset** sono `debug` (controlli di memoria, più lento), `release` e `web`. Ognuno ha la sua cartella in `build/`.
- **Gli esempi**, nella versione web, sono incorporati nel file `.wasm`.

Un file `.cpp` nuovo va aggiunto all'elenco della sua libreria: CMake non lo trova da solo.

---

## 14. I test

Ogni strato ha il suo programma di test, collegato solo alla libreria che prova.

| Programma | Metodo |
|---|---|
| `core_tests` | esempi singoli, tracce di riferimento, proprietà su reti casuali |
| `app_tests` | si inviano azioni e si guarda lo stato |
| `composed_tests` | si costruiscono ordinamento e macchina di Turing e si provano su tutti gli ingressi |
| `ui_tests` | si simulano mouse e tastiera, senza finestra |
| `engine_benchmark` | misura la velocità, solo in `release` |

**Le tracce di riferimento** in `tests/golden/` vengono da `tools/reference_model.py`, un'implementazione in Python scritta per essere evidente e non veloce. Il motore deve riprodurre spike, potenziali e refrattarietà a ogni passo. Se un giorno riscrivi il motore, è questo che ti dice se è ancora giusto.

**I test dell'interfaccia** usano la classe `Screen`, in cima a `tests/ui/gestures_test.cpp`, con metodi come `click`, `drag` e `press`. ImGui funziona anche senza scheda grafica: basta non mandare il risultato allo schermo.

**Le macchine composte** nascono in `tests/app/composed.cpp`, dove una classe `Editor` invia le stesse azioni dell'interfaccia. È anche un buon esempio di come costruire un circuito da programma.

---

## 15. I limiti del progetto attuale

Scelte ragionevoli oggi, che potrebbero diventare strette. Sapere dove sono evita di scoprirle per caso.

| Limite | Perché è così | Quando peserebbe | Da dove si comincerebbe |
|---|---|---|---|
| Un solo thread, sulla CPU | basta con ampio margine | reti molto oltre 10.000 neuroni | sostituire `Simulator`, lasciando `Network` com'è |
| Annulla copia tutto | impossibile sbagliare | con 100.000 sinapsi ogni copia pesa circa 2,5 MB, 100 copie circa 250 | abbassare `kLimit`, o condividere le parti uguali |
| Ogni modifica ricompila tutta la rete | niente aggiornamenti parziali da mantenere | editing di reti enormi | `replaceCircuit` |
| Tornare indietro riparte da zero | usa solo il determinismo | simulazioni di milioni di passi | aggiungere gli spike in viaggio alle copie di `snapshots_` |
| Memoria proporzionale al ritardo massimo | accesso immediato | molti neuroni e un ritardo lunghissimo | `arriving_` |
| `hitTest` scorre tutti gli elementi | poche migliaia sono istantanee | reti enormi | una griglia di ricerca in `CircuitShape` |
| I moduli inseriti diventano neuroni sciolti | formato e motore restano semplici | circuiti con molti livelli | formato dei file e `Circuit`: è un cambiamento grande |

La separazione tra `Circuit`, `Network` e `Simulator` è ciò che rende affrontabile il primo: un motore nuovo, anche su GPU, riceverebbe una `Network` e dovrebbe solo riprodurre le tracce.

---

## 16. Aggiungere una funzione, dall'inizio alla fine

Un esempio completo, su qualcosa che oggi **non c'è**: "Seleziona tutto" con Ctrl+A. Tocca ogni strato una volta, ed è un buon primo esercizio.

**1. L'azione**, in `src/app/state.h`, vicino alle altre della selezione. Va aggiunta anche all'elenco `Action`:

```cpp
struct SelectAll {};
```

A questo punto il programma non compila: manca la sua `apply`.

**2. Il significato**, in `src/app/state.cpp`:

```cpp
void apply(AppState& state, const SelectAll&) {
    state.selection = {};
    for (const Neuron& n : state.circuit.neurons) state.selection.neurons.insert(n.id);
}
```

Non modifica il circuito, quindi non passa da `change` e non si annulla.

**3. Il test**, in `tests/app/state_test.cpp`:

```cpp
TEST_CASE("select all takes every neuron") {
    AppState state;
    update(state, AddNeuron{{0, 0}, false});
    update(state, AddNeuron{{3, 0}, false});
    update(state, SelectAll{});
    CHECK(state.selection.neurons.size() == 2);
}
```

**4. Il tasto**, in `handleShortcuts`, `src/ui/ui.cpp`:

```cpp
    on(ImGuiMod_Ctrl | ImGuiKey_A, SelectAll{});
```

Dentro un campo di testo Ctrl+A continua a selezionare il testo, perché `handleShortcuts` si ferma se si sta scrivendo. La lettera A è già in `kOurs`, quindi funziona anche nel browser.

**5. La specifica**: una riga in `docs/SPEC.md`.

Per i casi più complessi, come un parametro nuovo del neurone, la sequenza dei passi è nel capitolo 11 della [guida ai guasti](GUASTI.md#11-ricette-per-le-modifiche).

### Tre domande prima di scrivere codice

1. **Cambia il calcolo?** Allora si parte da `MODEL.md` e dal modello in Python, non dal C++.
2. **Cambia ciò che si salva?** Allora riguarda anche il formato dei file e quelli già esistenti.
3. **È solo un modo nuovo di fare cose già possibili?** Allora basta l'interfaccia, e forse un'azione che esiste già.
