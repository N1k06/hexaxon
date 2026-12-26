# Fasi di lavoro

Ogni fase finisce con qualcosa che si può usare o verificare. Se ne apre una sola alla volta.

| Fase | Risultato | Stato |
|---|---|---|
| 0 Ossatura | si compila, si apre una finestra, i test girano | completata |
| 1 Motore | i circuiti d'esempio girano nei test | completata |
| 2 Vedere | si apre un esempio e lo si guarda funzionare | completata |
| 3 Disegnare | si costruisce, si corregge e si salva un circuito | completata |
| 4 Capire | si vede nel tempo che cosa è successo e perché | completata |
| 5 Comporre | si assembla la macchina di Turing: **1.0** | completata |
| 6 Nel browser | la stessa applicazione gira in una pagina web | completata |
| 7 Pubblicazione | l'app si apre da un indirizzo pubblico | completata |

**Come si chiude una fase.** Tutte le caselle spuntate, test verdi, prova manuale fatta da Nicola. Poi si aggiorna la tabella. Le idee nate per strada vanno nel parcheggio in fondo, non nella fase in corso.

---

## Fase 0: Ossatura

- [x] Repository git, struttura delle cartelle e librerie come in `ARCHITECTURE.md`
- [x] Configurazioni CMake `debug` (con ASan e UBSan) e `release` in `CMakePresets.json`
- [x] Finestra con un esagono disegnato tramite `ImDrawList`
- [x] Un test doctest per `core` e uno per `app`
- [x] Comandi verificati e scritti in `CLAUDE.md`

**Prova:** da una copia pulita, i comandi di `CLAUDE.md` compilano, passano i test e aprono la finestra.

## Fase 1: Motore

- [x] `Circuit` con le regole di validità
- [x] Lettura e scrittura `.hxn`, con errori che indicano l'elemento sbagliato
- [x] `compile` e `Simulator`
- [x] Test sulle tracce in `tests/golden/`: spike, potenziali e refrattarietà uguali a ogni passo
- [x] Test delle proprietà P2–P8 su reti casuali
- [x] Misura in release: almeno 1.000 passi/s con 10.000 neuroni e 100.000 sinapsi

**Prova:** solo test, niente interfaccia. Non si passa oltre finché una sola traccia differisce.

## Fase 2: Vedere

- [x] `AppState`, `Action`, `update`, `tick`
- [x] Griglia puntinata, pan, zoom
- [x] Neuroni e sinapsi come in `canvas.png`, contatti come in `contacts.png`
- [x] Apertura di un file da riga di comando
- [x] Avvia, pausa, passo, azzera, velocità
- [x] Stato visibile: spike, riempimento, refrattarietà, spike in viaggio

**Prova:** `hexaxon examples/rule110.hxn` e gli altri sei; si segue a occhio uno spike dall'ingresso all'uscita del rivelatore.

## Fase 3: Disegnare

- [x] Creare, spostare ed eliminare neuroni e sinapsi
- [x] Collegamento automatico dei confinanti, con anteprima e Ctrl per evitarlo
- [x] Inversione delle sinapsi con `R`
- [x] Selezione singola, multipla e a rettangolo
- [x] Ispettore, anche su più elementi
- [x] Annulla e ripeti su ogni modifica
- [x] Nuovo, apri, salva, salva con nome; avviso se ci sono modifiche non salvate
- [x] Impulso manuale con `S`
- [x] Modifica durante la simulazione secondo la regola di `SPEC.md`

**Prova:** ricostruire da zero `generator` senza guardare il file, salvarlo, riaprirlo, farlo girare. Poi ricostruire `ring` posando i neuroni uno accanto all'altro e correggendo solo i versi e i segni sbagliati.

## Fase 4: Capire

- [x] Raster dei neuroni osservati, che scorre con il tempo
- [x] Grafico del potenziale del neurone selezionato, con la soglia
- [x] Clic su un passo del raster: la simulazione torna a quel passo (rieseguendo da zero)
- [x] Ispettore: per lo spike corrente, quali ingressi lo hanno causato

**Prova:** cambiare a caso una soglia in `detector` e trovare l'errore usando solo l'interfaccia.

## Fase 5: Comporre

- [x] Copia, incolla, duplica, anche tra file diversi
- [x] "Inserisci circuito…": il contenuto di un `.hxn` arriva come selezione da posizionare
- [x] Ricerca di un neurone per etichetta
- [x] Rete di ordinamento a 4 ingressi composta con `comparator`, salvata in `examples/`
- [x] Macchina di Turing che inverte bit, composta con gli altri moduli, salvata in `examples/`

**Prova:** la macchina di Turing si ferma con il nastro invertito, su più nastri iniziali.

## Fase 6: Nel browser

Firefox e Chromium recenti, solo su computer: niente telefoni e gesti touch. La pagina si prova su `localhost`; pubblicarla è fuori dalla fase.

- [x] Preset `web` con Emscripten: gli stessi sorgenti producono una pagina statica
- [x] I test di `core`, `app` e circuiti composti passano anche in WebAssembly, con le stesse tracce golden
- [x] La pagina disegna con WebGL 2 e segue dimensione e scala della finestra
- [x] Apri e Inserisci leggono un file scelto dall'utente; Salva lo scarica
- [x] Copia e incolla con gli appunti del browser, anche verso l'app desktop
- [x] Scorciatoie: quelle del browser non interferiscono; avviso se si chiude la scheda con modifiche non salvate
- [x] Menu "Esempi", solo nel web, con i nove circuiti inclusi nella pagina
- [x] Misura con 10.000 neuroni e 100.000 sinapsi: si scrive il risultato, senza un minimo da raggiungere
  - Motore in Node: 5.800 passi/s. Pagina in Firefox: circa 15 ms per frame, tra calcolo e invio dei dati alla grafica. Con la grafica emulata in software il frame dura 185 ms; su una GPU vera non è misurato.

**Prova:** in Firefox si apre `turing` dal menu, si cambia il nastro e la macchina si ferma con il nastro invertito. Poi si salva il file e lo si riapre nell'app desktop.

## Fase 7: Pubblicazione

- [x] Creare il repository su GitHub: <https://github.com/N1k06/hexaxon>
- [x] Pubblicare la versione web su GitHub Pages: <https://n1k06.github.io/hexaxon/>

Codice e sito pubblici, licenza MIT. Il sito si aggiorna da solo a ogni push su `master`, se i test passano.

**Prova:** la pagina pubblicata si apre in Firefox e in Chromium, e `turing` si ferma con il nastro invertito.

---

## Parcheggio

Idee valide, fuori dalle fasi. Una rientra solo quando c'è un motivo concreto scritto accanto.

| Idea | Rientra quando |
|---|---|
| Moduli riutilizzabili con ingressi e uscite | la fase 5 dimostra che il copia-incolla non basta |
| Motore su GPU | esiste una rete reale troppo lenta su CPU |
| Induzione di un circuito da un raster obiettivo | la 1.0 è chiusa: è ricerca, conviene un programma a parte che usa `core` |
| Apprendimento (STDP e simili) | come sopra; richiede di estendere `MODEL.md` |
| Verifica formale: "`out` spara sempre se…" | la 1.0 è chiusa. Possibile perché le reti sono automi finiti |
| Importazione dei vecchi file `.xgr` di eveNNt | si ritrovano file che vale la pena recuperare |
| Percorsi delle sinapsi lungo la griglia | i circuiti della fase 5 risultano illeggibili |
| Interfaccia e README in inglese | si decide di farlo conoscere fuori dall'Italia, per esempio con un articolo o su Hacker News |
