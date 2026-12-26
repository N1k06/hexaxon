# Architettura

## Il pattern: Model–View–Update

Un solo stato, un solo punto in cui cambia, una vista che lo ridisegna da capo a ogni frame.

```
        ┌───────────────── AppState ─────────────────┐
        │ circuito · selezione · cronologia ·        │
        │ sessione di simulazione · camera           │
        └──────┬──────────────────────────▲──────────┘
               │ const                    │
               ▼                          │
        ui: draw(state) ──► Action ──► app: update(state, action)
```

1. La UI legge `const AppState&`, disegna e accoda delle `Action`. Non modifica mai lo stato.
2. Finito il disegno, `update` applica le azioni in ordine.
3. Se la simulazione è attiva, `tick` esegue i passi dovuti.

**Perché questo.** Dear ImGui ridisegna già tutto a ogni frame: avere una sola fonte di verità ed eventi in uscita è il suo uso naturale. In più l'intera applicazione si prova senza finestra: un test è una lista di `Action` e un controllo sullo stato.

**Perché non altro.** MVC e MVVM servono a tenere sincronizzati widget che conservano uno stato, e in ImGui non ce ne sono. Un ECS conviene con molti tipi di entità componibili: qui sono due. Ports & adapters aggiunge interfacce utili solo con più implementazioni dello stesso servizio.

## Moduli

Tre librerie statiche e un eseguibile. Le dipendenze vanno solo verso il basso e le fa rispettare CMake: `core` e `app` non vedono ImGui, GLFW né OpenGL.

```
src/
  main.cpp      contesto OpenGL e frame, uguali ovunque
  platform.h    ciò che cambia con il sistema: finestre file, appunti, salvataggio, ciclo
                lo realizzano desktop.cpp e browser.cpp, uno per build
  web/          la pagina che ospita la versione web
  ui/           canvas, ispettore, raster, barra       → app, core, ImGui
  app/          AppState, Action, update, History, tick → core
  core/         Circuit, coordinate esagonali,
                Network, Simulator, lettura/scrittura  → libreria standard, nlohmann/json
tests/          core e app, più tests/golden/
```

### core

- `Circuit`: ciò che si disegna e si salva. Tipo valore con due vettori, neuroni e sinapsi, identificati da id stabili. Le regole di validità stanno qui, in un solo posto, usate sia dall'editor sia dalla lettura dei file.
- `Network`: ciò che si calcola. `compile(const Circuit&)` produce vettori contigui con indici densi e sinapsi raggruppate per neurone di partenza. Non contiene posizioni né etichette ed è confrontabile con `==`.
- `Simulator`: una `Network` più lo stato (v, ρ, spike in viaggio in un buffer circolare lungo quanto il ritardo massimo + 1). `step()` esegue un passo di `MODEL.md`.

### app

- `Action`: `std::variant` di piccole struct (`AddNeuron`, `MoveSelection`, `SetThreshold`, `StepOnce`, …). Il nome dice cosa vuole l'utente, non quale tasto ha premuto.
- `update(AppState&, const Action&)`: unica funzione che modifica lo stato. Un'azione non valida lascia tutto com'era e imposta un messaggio.
- `History`: copie intere di `Circuit`, al massimo 100. Niente operazioni inverse da scrivere per ogni comando.
- Regola dei contatti: una funzione pura in `app` confronta il circuito prima e dopo il gesto e restituisce le sinapsi da creare, con il loro verso. La usano sia `update` sia l'anteprima, così non possono divergere.
- Dopo ogni modifica si ricompila: se la nuova `Network` è uguale alla precedente la simulazione prosegue, altrimenti riparte. È la regola di `SPEC.md`, senza casi speciali.
- `tick(AppState&, dt)`: esegue i passi richiesti dalla velocità, entro 8 ms per frame.

### ui

- Una funzione per pannello, `(const AppState&, UiState&, ActionQueue&)`.
- `UiState` contiene solo gesti a metà (trascinamento, rettangolo, testo in digitazione), i font e la geometria derivata dal circuito (decisione 9). Un trascinamento diventa una sola azione, e quindi un solo annulla, al rilascio.
- La geometria del canvas (porte, curve, hit test) sta in funzioni pure separate dal disegno, così si può provare.

## Vincoli

- **C++20, CMake ≥ 3.24.** Dipendenze con `FetchContent` a versione fissa: Dear ImGui v1.93.1, GLFW 3.4, nlohmann/json v3.12.0, doctest v2.5.3. Dalla fase 3 anche nativefiledialog-extended v1.4.1. Per il web, Emscripten con la porta `contrib.glfw3`. Nessun'altra senza una decisione scritta qui sotto.
- **OpenGL 3.0, WebGL 2 nel browser, con il backend `imgui_impl_opengl3`**; si disegna solo con `ImDrawList`, senza shader propri.
- **Un solo thread.** Il corpo del ciclo è una funzione `frame()` senza attese: nel browser la chiama la pagina.
- **Nessuna virgola mobile in `core/`**, a parte la conversione tra coordinate esagonali e piane.
- **Layout fisso**: niente finestre ImGui mobili.
- Interfaccia nitida anche con scala 2.0 su Wayland.

## Decisioni

Una riga ciascuna, si aggiunge in fondo. Per cambiarne una se ne scrive una nuova che la sostituisce.

| N. | Decisione | Motivo |
|---|---|---|
| 1 | Model–View–Update | vedi sopra |
| 2 | Annulla tramite copie del circuito | semplice e corretto per costruzione; un circuito tipico pesa pochi KB |
| 3 | Motore sparso su interi, senza librerie di algebra lineare | il costo dipende da neuroni e spike, non da n²; un prototipo non ottimizzato supera 10.000 passi/s con 10.000 neuroni e 100.000 sinapsi |
| 4 | Separare `Circuit` e `Network` | editor e motore evolvono da soli; un futuro motore GPU sostituirebbe solo `Simulator` |
| 5 | Nessuna GPU nella 1.0 | con i numeri della riga 3 non serve |
| 6 | La vicinanza crea sinapsi esplicite, non è essa stessa una sinapsi | file e motore restano indipendenti dalla geometria; peso, segno e verso di un contatto si modificano come gli altri |
| 7 | Verso dei contatti dato dalla posizione | non dipende dall'ordine di disegno, e i moduli accostati si collegano da sinistra a destra |
| 8 | Font DejaVu Sans, normale e grassetto, in `assets/fonts/` e incorporato nell'eseguibile | quello integrato in ImGui non ha −, → e le lettere greche |
| 9 | La geometria del canvas si calcola una volta per ogni revisione del circuito e si conserva in `UiState` | ricalcolarla a ogni frame costa troppo con 100.000 sinapsi; dipende solo dal circuito, quindi non può divergere |
| 10 | Le finestre Apri e Salva passano dal portale di sistema (`NFD_PORTAL`) | l'app dipende solo da D-Bus invece che da GTK |
| 11 | `app` chiede una finestra di file con un campo dello stato, `main` la apre e risponde con un'azione | `app` resta senza dipendenze di sistema e l'avviso sulle modifiche non salvate si prova senza finestra |
| 12 | La cronologia conserva gli spike e una copia dello stato ogni 100 passi; il grafico del potenziale si ricalcola da lì | conservare il potenziale di tutti i neuroni a ogni passo costerebbe centinaia di MB con reti grandi; per tornare a un passo si riesegue da zero |
| 13 | Nel browser GLFW è la porta `contrib.glfw3`, nella versione che arriva con Emscripten | quella incorporata non ha gli appunti; è la scelta consigliata da ImGui |
| 14 | Nel browser i file aperti e salvati passano da una copia nella memoria della pagina | `app` legge e scrive percorsi come sul desktop; caricare e scaricare restano in `browser.cpp` |
| 15 | Il sito lo compila e lo pubblica una GitHub Action, solo se i test in WebAssembly passano; la versione di Emscripten è fissata lì | non può uscire una versione rotta, e si aggiorna senza passaggi a mano |
| 16 | Verso dei contatti dal neurone creato prima a quello creato dopo; sostituisce la 7 | disegnando un circuito si segue il segnale, che non va sempre da sinistra a destra |
