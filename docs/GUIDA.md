# Guida a Hexaxon

Questa guida spiega come funziona Hexaxon, dal singolo neurone fino al codice. È scritta per essere letta in ordine, con l'app aperta accanto.

Per lo sviluppo c'è il [manuale tecnico](MANUALE_TECNICO.md), che spiega il codice in dettaglio. Se qualcosa si è rotto, c'è la [guida ai guasti](GUASTI.md).

Non sostituisce gli altri documenti. Se qualcosa non coincide, valgono loro: `MODEL.md` per il comportamento delle reti, `SPEC.md` per l'interfaccia e i file, `ARCHITECTURE.md` per la struttura del codice.

**Indice**

1. [L'idea in due pagine](#1-lidea-in-due-pagine)
2. [Il neurone](#2-il-neurone)
3. [Le sinapsi e il tempo](#3-le-sinapsi-e-il-tempo)
4. [I mattoni: piccoli circuiti da riconoscere](#4-i-mattoni-piccoli-circuiti-da-riconoscere)
5. [Usare l'applicazione](#5-usare-lapplicazione)
6. [I circuiti d'esempio, uno per uno](#6-i-circuiti-desempio-uno-per-uno)
7. [La rete di ordinamento](#7-la-rete-di-ordinamento)
8. [La macchina di Turing](#8-la-macchina-di-turing)
9. [Trovare un errore in un circuito](#9-trovare-un-errore-in-un-circuito)
10. [Il formato dei file](#10-il-formato-dei-file)
11. [Com'è fatto il programma](#11-comè-fatto-il-programma)
12. [Il motore](#12-il-motore)
13. [Lo stato e le azioni](#13-lo-stato-e-le-azioni)
14. [L'interfaccia](#14-linterfaccia)
15. [Desktop e browser](#15-desktop-e-browser)
16. [Come sappiamo che è giusto](#16-come-sappiamo-che-è-giusto)
17. [Esercizi](#17-esercizi)
18. [Percorso di lettura del codice](#18-percorso-di-lettura-del-codice)
19. [Glossario](#19-glossario)

Per studiare i circuiti bastano i capitoli 1–9. Per capire il programma, 10–18.

---

## 1. L'idea in due pagine

Hexaxon è un CAD per circuiti di neuroni. Si dispongono neuroni su una griglia, si collegano con sinapsi, si preme Avvia e si guarda che cosa succede.

I neuroni comunicano con un solo tipo di segnale, lo **spike**: un impulso che c'è o non c'è. Uno spike non ha un'intensità. L'informazione sta in **quali** neuroni sparano e in **quali istanti**.

Il tempo avanza a passi: 0, 1, 2, 3… A ogni passo ogni neurone somma ciò che gli arriva, decide se sparare e, se spara, manda uno spike lungo le sue sinapsi. Lo spike arriva uno o più passi dopo.

Tutto è fatto di numeri interi, senza casualità e senza arrotondamenti. Lo stesso circuito produce sempre lo stesso risultato, su qualunque computer. È una scelta precisa: qui i neuroni non imitano la biologia nei dettagli, sono componenti con cui **costruire** qualcosa, come le porte logiche.

Il disegno che riassume una simulazione è il **raster**: una riga per neurone, una colonna per passo, un segno dove il neurone ha sparato. In questa guida i raster sono scritti così:

```
         0123456789
      a  #..#......
      x  .#..#.....
```

`a` spara ai passi 0 e 3, `x` ai passi 1 e 4.

Due cose da tenere distinte fin dall'inizio:

- **Il circuito** è ciò che si disegna e si salva: neuroni, posizioni, etichette, sinapsi.
- **La simulazione** è ciò che il circuito fa nel tempo. Non si salva, perché basta rieseguirla.

La posizione dei neuroni non cambia il calcolo. Contano solo le sinapsi. La vicinanza può *far nascere* una sinapsi mentre si disegna, ma poi quella sinapsi è un dato come gli altri.

---

## 2. Il neurone

Un neurone è un contatore con una soglia. Ha due numeri che cambiano nel tempo:

- il **potenziale** `v`, che parte da 0 e cresce con gli ingressi;
- la **refrattarietà residua** `ρ` (rho), cioè per quanti passi ancora resterà sordo.

E tre parametri che scegli tu:

| Parametro | Simbolo | Default | In parole |
|---|---|---|---|
| Soglia | θ | 1 | quanto potenziale serve per sparare |
| Refrattarietà | R | 0 | quanti passi ignora tutto dopo uno spike |
| Perdita | λ | 0 | quanto potenziale svanisce a ogni passo |

### Che cosa succede a ogni passo

Se il neurone è **refrattario** (ρ > 0), non ascolta: scala ρ di uno e basta. Gli ingressi arrivati in quel passo sono persi.

Altrimenti, nell'ordine:

1. **perde**: toglie λ dal potenziale, senza scendere sotto 0;
2. **somma** tutti gli ingressi arrivati in quel passo, positivi e negativi insieme;
3. se il risultato è negativo, lo porta a 0;
4. **confronta** con la soglia: se la raggiunge spara, il potenziale torna a 0 e inizia la refrattarietà. Altrimenti conserva il risultato.

In una formula: `u = max(0, max(0, v − λ) + I)`, e spara se `u ≥ θ`.

### Tre dettagli che contano

**Dopo lo spike il potenziale torna a zero, qualunque valore avesse raggiunto.** Con soglia 3, arrivare a 3 o a 50 è lo stesso: l'eccesso si perde.

**Il potenziale non diventa mai negativo.** Inibire un neurone già a zero non lascia un "debito". Per tenere zitto un neurone a lungo bisogna inibirlo a ogni passo.

**Gli ingressi dello stesso passo si sommano prima di tutto il resto.** Un +1 e un −1 contemporanei si annullano. Lo stesso +1 e −1 in passi diversi no: con soglia 1 il +1 fa sparare subito, e il −1 arriva tardi.

### Tre esempi

**Accumulo.** Soglia 3, ingressi di peso 1 da `a`:

```
         0123456789
      a  ##..#.....
      x  .....#....
      v  0122200000
```

Il potenziale sale a 1, poi a 2, resta a 2 finché non arriva altro. Il terzo spike lo porta a 3 e `x` spara. Senza perdita, il neurone ricorda per sempre.

**Perdita.** Soglia 3, perdita 1, ingressi di peso 2:

```
         0123456789
      a  ##..#.....
      x  ..#.......
      v  0200021000
```

I primi due spike sono vicini: al passo 2 restano 2 − 1 = 1, più 2 fa 3, spara. Il terzo spike è solo: il potenziale sale a 2 e poi svanisce, 1, 0. Con la perdita il neurone sente solo ingressi ravvicinati.

**Refrattarietà.** Soglia 1, refrattarietà 2, ingresso a ogni passo:

```
         0123456789
      a  #######...
      x  .#..#..#..
```

Dopo ogni spike `x` ignora due ingressi. Due suoi spike distano almeno R + 1 passi.

### Il caso speciale: perdita massima

Con `λ = θ − 1` il potenziale rimasto svanisce sempre per intero, perché sotto soglia `v` vale al massimo θ − 1. Il neurone non ha più memoria: spara solo se gli ingressi **di quel passo** raggiungono la soglia. È una **porta logica**, ed è il modo più usato di impostare un neurone in questi circuiti. Per questo la perdita non può superare θ − 1: valori più grandi farebbero la stessa cosa.

### Lo stimolo

Uno **stimolo** è un elenco di istanti in cui un neurone riceve un impulso dall'esterno, pari alla sua soglia. Di solito quindi lo fa sparare. È però corrente come le altre: se il neurone è refrattario va persa, e un'inibizione contemporanea può annullarla.

Gli stimoli fanno parte del circuito e si salvano. L'impulso manuale, con un doppio clic sul neurone o con il tasto `S`, ha lo stesso effetto ma vale solo per la simulazione in corso.

---

## 3. Le sinapsi e il tempo

Una sinapsi va da un neurone a un altro, o a sé stesso. Ha due numeri:

| Parametro | Simbolo | Default | In parole |
|---|---|---|---|
| Peso | w | 1 | quanto aggiunge al potenziale; negativo inibisce, mai 0 |
| Ritardo | d | 1 | quanti passi impiega lo spike ad arrivare, da 1 a 1000 |

Tra due neuroni ci possono essere più sinapsi nello stesso verso, purché con ritardi diversi: lo stesso spike arriva così in momenti diversi, anche con segni opposti. Con lo stesso ritardo ce n'è una sola: per un peso doppio si usa peso 2, non due sinapsi.

**Il ritardo minimo è 1.** Uno spike al passo 5 non può avere effetto prima del passo 6. Quindi a ogni passo tutto dipende solo dal passato: non esistono dubbi su chi venga calcolato prima, e i cicli non creano paradossi.

**Il ritardo è una scorciatoia.** Una sinapsi con ritardo 3 fa la stessa cosa di una catena con due neuroni in mezzo:

```
a ──(ritardo 3)──► x           a ──► p ──► q ──► y

         01234567
      a  #.......
      p  .#......
      q  ..#.....
      x  ...#....
      y  ...#....
```

Il segnale viaggia nella sinapsi, non occupa il neurone: se `a` spara a ogni passo, nella sinapsi ci sono tre spike in viaggio insieme.

### Contare i ritardi

Quasi tutti gli errori nei circuiti sono errori di tempo: due segnali che dovevano arrivare insieme arrivano a un passo di distanza. La regola è semplice: **il tempo di un percorso è la somma dei ritardi delle sue sinapsi**. Se due percorsi si incontrano in un neurone che deve vederli insieme, le due somme devono essere uguali. Se non lo sono, si allunga il ritardo del percorso più breve.

---

## 4. I mattoni: piccoli circuiti da riconoscere

Gli esempi più grandi sono combinazioni di pochi schemi. Impararli a vista rende leggibile tutto il resto.

### OR: almeno uno

Soglia 1, più ingressi di peso 1. Spara se arriva almeno uno spike. È un neurone con i valori di default: ogni punto in cui si uniscono più sinapsi è un OR.

### AND: tutti insieme

Soglia 2, **perdita 1**, due ingressi di peso 1:

```
         0123456789
      a  #..#..#...
      b  .#.#...#..
      x  ....#.....
```

Spara solo per la coppia contemporanea al passo 3. La perdita è essenziale: senza, il primo spike resterebbe in memoria e `x` sparerebbe anche ai passi 2 e 8, per coppie sfasate. In generale, un AND a n ingressi ha soglia n e perdita n − 1.

### Interruttore con memoria (latch)

Un neurone con soglia 1 e una sinapsi verso sé stesso. Una volta acceso spara a ogni passo, per sempre:

```
         012345678901
     on  #...........
    off  .....#......
      x  .#####......
```

`on` lo accende. `off`, con peso −1, arriva al passo 6 insieme allo spike che `x` manda a sé stesso: la somma è 0 e il ciclo si spezza. È la forma più semplice di memoria: un bit.

### Vietare

Un'inibizione cancella un segnale solo se arriva **nello stesso passo**. Così un latch può fare da cancello: finché è acceso, tiene spento un altro neurone.

### NOT

Il silenzio non può causare niente: senza spike in viaggio non ne nascono di nuovi. Per dire "spara quando `a` tace" serve quindi un neurone sempre attivo, che `a` inibisce:

```
         012345678901
    osc  .###########
      a  ....##......
      x  ..###..#####
```

### Orologio

Un latch che alimenta un neurone di soglia n, senza perdita, dà uno spike ogni n passi. È il `clock` di `generator`.

### Ritardo e finestra

Un segnale che ne accende un altro e, attraverso una sinapsi con ritardo più lungo, lo spegne, crea una **finestra** di durata fissa. In `memory` la usano sia la cancellazione sia la lettura.

---

## 5. Usare l'applicazione

### Avviarla

```
cmake --preset release && cmake --build --preset release
./build/release/hexaxon examples/detector.hxn
```

La finestra ha quattro zone: la **barra** in alto, il **canvas** con il circuito, l'**ispettore** a destra, il **raster** in basso.

### Leggere il canvas

- Ogni **esagono** è un neurone. Il numero è la soglia, sopra c'è l'etichetta.
- **Blu con freccia**: sinapsi eccitatoria. **Arancione con barretta**: inibitoria.
- Il **peso** è scritto solo se diverso da ±1, il **ritardo** solo se diverso da 1, per esempio `d9`.
- Due neuroni confinanti collegati appaiono **attaccati**, uniti da un ponte colorato. Se resta un vuoto, non c'è sinapsi.
- Un ponte **diviso in corsie** contiene più sinapsi. Un ponte con **×3** ne contiene tre nello stesso verso, con ritardi diversi: passaci sopra col mouse per leggerle, cliccalo per averne l'elenco nell'ispettore.
- **Riempimento parziale**: il potenziale rispetto alla soglia. **Pieno e più chiaro**: ha sparato in questo passo. **Attenuato**: refrattario.
- Una **sinapsi più chiara** sta trasportando almeno uno spike: resta accesa per tanti passi quanto è il suo ritardo.

La rotella ingrandisce verso il cursore. Il tasto centrale, o Spazio e trascinamento, sposta la vista. Vista → Adatta inquadra tutto.

### Disegnare

L'etichetta in basso a sinistra nel canvas dice in che modalità sei: **Selezione**, **Disegna** o **Posa** (quando incolli o inserisci un circuito).

| Per fare questo | Si fa così |
|---|---|
| Creare un neurone | doppio clic su un punto vuoto |
| Crearne molti | premere `D` o il pulsante **Disegna**: un neurone chiaro segue il mouse e un clic lo posa; `D` o Esc per smettere |
| Creare una sinapsi | trascinare dal **bordo** di un neurone a un altro; il contorno si illumina quando sei nel punto giusto |
| Crearla inibitoria | lo stesso, tenendo Alt |
| Creare una seconda sinapsi nello stesso verso | trascinare di nuovo: nasce con il primo ritardo libero, che si cambia nell'ispettore |
| Collegare un neurone a sé stesso | trascinare dal bordo, uscire e rientrare |
| Spostare | trascinare dal **centro**; il contorno rosso indica un posto occupato |
| Selezionare più elementi | Shift+clic, oppure un rettangolo partendo dal vuoto |
| Passare da un elemento all'altro | selezionarne uno e premere ← o →: scorrono tutti i neuroni, poi tutte le sinapsi |
| Invertire una sinapsi | selezionarla e premere `R` |
| Eliminare | Canc |
| Annullare, ripetere | Ctrl+Z, Ctrl+Shift+Z |
| Copiare, incollare, duplicare | Ctrl+C, Ctrl+V, Ctrl+D; un clic posa la copia, Esc la abbandona |
| Usare un altro circuito come pezzo | File → Inserisci circuito… |
| Cercare un'etichetta | Ctrl+F; Invio passa alla successiva |

**Il collegamento automatico.** Quando un neurone diventa confinante con un altro, nasce una sinapsi di peso 1 e ritardo 1. Il verso va dal neurone creato prima a quello creato dopo, da qualunque lato si trovino: per una catena basta posare i neuroni nell'ordine del segnale. Se serve l'opposto, si seleziona la sinapsi e si preme `R`. Durante il gesto un ponte tratteggiato mostra che cosa nascerà. Tenendo **Ctrl** al rilascio non nasce nulla. Allontanare due neuroni non elimina la sinapsi: il ponte diventa una curva.

**L'ispettore** modifica tutta la selezione insieme. Se i valori sono diversi, il campo mostra "vari". Negli stimoli si scrivono gli istanti separati da virgole o spazi. Se abbassi la soglia sotto la perdita, la perdita si riduce da sola a θ − 1.

### Simulare

**Avvia**, **Pausa**, **Passo** e **Azzera** fanno ciò che dicono; il menu sceglie la velocità, da 1 passo al secondo a "massima". Un **doppio clic su un neurone** gli manda un impulso; `S` lo manda a tutti quelli selezionati. Un **anello** dentro il neurone, e la voce "Impulso" nell'ispettore, dicono che l'impulso è in attesa. L'effetto si vede al passo successivo: in pausa, premi Passo. Un neurone refrattario ignora l'impulso e un'inibizione può annullarlo: l'anello non promette uno spike.

Si può modificare il circuito mentre gira. Se la modifica cambia il calcolo, la simulazione riparte da capo e continua da sola se era in corso. Se cambia solo il disegno, come una posizione o un'etichetta, prosegue.

### Osservare

- Il **raster** mostra i neuroni con etichetta, più quello selezionato. Con due o più neuroni selezionati mostra solo quelli. La rotella scorre nel tempo, Maiusc+rotella tra le righe. Conserva gli ultimi 10.000 passi.
- **Cliccando un passo** la simulazione torna esattamente lì. I passi successivi restano attenuati e si possono cliccare.
- Con **un solo** neurone selezionato compare il **grafico del potenziale**, allineato al raster. La linea tratteggiata è la soglia. Allo spike la barra mostra il valore raggiunto prima di tornare a zero.
- Se il neurone selezionato ha appena sparato, l'ispettore spiega **perché**: potenziale rimasto, stimolo, e ogni spike arrivato, con la provenienza, l'istante di partenza e il peso.

---

## 6. I circuiti d'esempio, uno per uno

Quasi tutti lavorano con **treni**: gruppi di spike che rappresentano un numero. Un treno occupa una finestra di al massimo 10 passi dal suo primo spike, e il suo valore è **quanti** spike contiene. Se gli spike sono tutti consecutivi, il treno è *compatto*.

Il modo migliore di leggere questo capitolo è aprire il file, procedere con Passo e controllare ogni affermazione.

### `ring`: far girare un messaggio

```
         012345678901234567890123
     in  ##.#....................
     r1  .##.#..##.#..##.#..##.#.
     r2  ..##.#..##.#..##.#..##.#
     r4  ....##.#..##.#..##.#..##
    out  .....##.#..##.#..##.#..#
```

Sei neuroni in cerchio, ognuno ripete al successivo. Ciò che entra gira per sempre, con periodo 6, e conserva la sua forma: `##.#` resta `##.#`.

Al centro c'è `clear`, che inibisce tutti e sei. Al passo 40 spara: al 41 ogni ripetizione riceve +1 e −1 insieme, e l'anello si svuota.

**Il limite** è la lunghezza. Un treno più lungo di 6 passi si morde la coda: gli spike ai passi 0 e 6 finiscono nello stesso posto e diventano uno. È anche l'esempio in cui tutte le sinapsi sono contatti.

### `fsm`: un tornello

Una macchina a due stati. Una moneta apre, una spinta richiude.

```
         012345678901234567890123456789
   coin  ......#..................#....
  coinT  .......#..................#...
 locked  ########.........##########...
unlocked ........#########..........###
  pushT  ................#.............
   push  ...............#..............
```

- `locked` e `unlocked` sono due **latch**. Uno solo è acceso, ed è lo stato.
- `coinT` è un **AND** tra "è chiuso" e "è arrivata una moneta": è la *transizione*.
- Quando scatta, `coinT` spegne `locked` (peso −2) e accende `unlocked` (peso +1).

Il peso è −2 e non −1 per sicurezza: annulla il ciclo del latch anche se nello stesso passo arriva un'altra accensione.

Una moneta a tornello già aperto non fa nulla, perché `coinT` non trova `locked`. Ogni automa finito si costruisce così: un latch per stato, un AND per transizione.

### `generator`: treni a ripetizione

```
         0123456789012345678901234567
     on  #...........................
    osc  .###########################
  clock  ...........#.........#......
   stop  ..............#.........#...
    out  ............###.......###...
```

- `on` accende `osc`, un latch che spara sempre.
- `clock` ha soglia 10 e conta gli spike di `osc`: uno spike ogni 10 passi. **La soglia di `clock` è il periodo.**
- `clock` accende `out`, che è un latch, e tre passi dopo, attraverso `stop`, lo spegne. **Il ritardo `clock` → `stop` è la lunghezza del treno.**
- `off` inibisce tutti con peso −20: ferma i latch e svuota anche il conteggio di `clock`.

### `detector`: riconoscere un numero

`out` spara se e solo se il treno su `in` ha esattamente 5 spike.

```
         012345678901234567890123456789012345
     in  ##.##...#...........###.............
    osc  .###########.........###########....
    end  ...........#...................#....
     ge  .........#..........................
     gt  ....................................
   isGe  ..........##........................
    out  ............#.......................
```

"Esattamente 5" si ottiene come "almeno 5, ma non almeno 6":

- `ge` ha soglia 5: scatta se gli spike sono almeno 5. `gt` ha soglia 6.
- `isGe` e `isGt` sono latch che ricordano le due risposte.
- `osc` parte con il primo spike e `end` ne conta 10: è il **cronometro** che dice "la finestra è finita, ora si decide".
- `out` è un AND: riceve +1 da `end`, +1 da `isGe`, −2 da `isGt`, con soglia 2. Spara solo se è finita, erano almeno 5 e non erano 6.
- `end` intanto azzera tutto, con pesi −20, e il circuito è pronto per il treno successivo.

Il primo treno ne ha 5 e `out` spara 12 passi dopo l'inizio. Il secondo ne ha 3: `ge` arriva a 3, non basta, `end` lo azzera.

Una finezza: `end` ha refrattarietà 1. L'ultimo spike di `osc` arriva a `end` un passo dopo che ha sparato. Senza refrattarietà resterebbe un 1 nel conteggio, e la finestra successiva si chiuderebbe troppo presto.

### `memory`: conservare un treno

```
          0123456789012345678901234567890123
   write  ###..#............................
   first  .#................................
   erase  ..##########......................
    cell  ....###..#....###..#....###..#....
    loop  .............###..#....###..#....#
    read  ....................#.............
    open  .....................##########...
     out  .........................###..#...
```

Un treno circola tra `cell` e `loop`. Le due sinapsi hanno ritardo 9 e 1, quindi il giro dura 10 passi: la finestra di un treno. È `ring`, con i ritardi al posto dei neuroni.

**Scrivere** deve prima cancellare il vecchio contenuto:

- `first` ha refrattarietà 9: spara per il primo spike del treno e ignora gli altri.
- Apre la finestra `erase`, che per 10 passi inibisce `loop` e cancella un giro completo.
- Intanto il nuovo treno entra in `cell` con ritardo 4 e arriva a `loop` quando la cancellazione è finita.

**Leggere** apre una finestra di 10 passi, `open`. In quella finestra `out`, che è un AND, lascia passare ciò che transita in `cell`.

La lettura può cominciare in qualunque punto del giro. Il treno esce quindi "ruotato", per esempio con gli ultimi spike prima dei primi, ma il **numero** di spike è sempre giusto. Questo dettaglio tornerà nella macchina di Turing.

### `comparator`: il più corto e il più lungo

Due treni compatti partono insieme da `a` e `b`. Il più corto esce da `min`, il più lungo da `max`.

```
         01234567890123456789
      a  #####...............
      b  ##..................
  aMore  ...###..............
   swap  ....################
   aMax  ............#####...
   bMin  ............##......
    min  .............##.....
    max  .............#####..
```

- `aMore` riceve +1 da `a` e −1 da `b`. Finché sparano entrambi vale 0. Quando `b` finisce e `a` continua, spara: `a` è più lungo. `bMore` è il simmetrico.
- La risposta resta in due latch: `swap` ("`a` è più lungo") e `keep` ("`b` è più lungo"). Ognuno, accendendosi, spegne l'altro.
- Nel frattempo i due treni viaggiano in quattro copie con ritardo 12, il tempo di decidere.
- All'arrivo il latch acceso vieta le due copie sbagliate, e passano le altre due.

Con treni uguali non scatta nessuno dei due: passano tutte e quattro le copie, e `min` e `max` emettono lo stesso treno, che è la risposta giusta. Il latch acceso resta tale fino al confronto successivo, senza danni.

### `rule110`: un automa cellulare

Una fila di 24 celle, accese o spente. A ogni generazione, che dura 2 passi, ogni cella guarda sé stessa e le due vicine:

> la nuova cella è accesa se lei **o** la vicina di destra erano accese, **tranne** quando erano accese tutte e tre

- `c5` riceve da sé stessa e da `c6` con ritardo 2: l'**OR**.
- `and5` ha soglia 3 e perdita 2, e riceve da `c4`, `c5`, `c6`: è l'**AND** a tre, e con peso −2 vieta la cella.
- Il percorso diretto dura 2 passi, quello attraverso l'AND 1 + 1: i conti tornano.

Nel raster appare il disegno triangolare tipico della Regola 110, che è famosa perché, con una fila infinita, può eseguire qualunque calcolo.

---

## 7. La rete di ordinamento

`sorting` ordina quattro treni compatti usando cinque `comparator`:

| Comparatore | Riceve | `min` va a | `max` va a |
|---|---|---|---|
| **A** | `in1`, `in2` | C | D |
| **B** | `in3`, `in4` | C | D |
| **C** | i minimi di A e B | `out1` | E |
| **D** | i massimi di A e B | E | `out4` |
| **E** | il massimo di C, il minimo di D | `out2` | `out3` |

Il ragionamento è quello di un torneo:

1. **A** e **B** ordinano le due coppie.
2. **C** confronta i due minimi: il suo minimo è il più corto di tutti. **D** confronta i due massimi: il suo massimo è il più lungo di tutti.
3. Restano due treni in mezzo, e **E** li ordina.

**I tempi.** Un `comparator` risponde 13 passi dopo, più 1 per passare al successivo: 14 per stadio. `out2` e `out3` attraversano tre comparatori, `out1` e `out4` solo due. Le loro sinapsi finali hanno quindi ritardo 15 invece di 1, e i quattro risultati escono insieme, dal passo 42:

```
           4444444444
           0123456789
     out1  ..##......      2
     out2  ..###.....      3
     out3  ..#####...      5
     out4  ..#######.      7
```

Gli ingressi del file erano 7, 2, 5 e 3.

---

## 8. La macchina di Turing

### Che cos'è

Una macchina di Turing ha un **nastro** diviso in celle, una **testina** che ne guarda una alla volta e un **programma**. Questa ha un programma minimo:

> Leggi la cella. Se è 0 scrivi 1, se è 1 scrivi 0, poi vai a destra. Se è vuota, fermati.

Il nastro ha 8 celle, e ciascuna può contenere 0, 1 o niente.

### Come si rappresenta un simbolo

| Simbolo | Spike nel treno |
|---|---|
| vuoto | 0 |
| 0 | 1 |
| 1 | 2 |

Il vuoto è il silenzio. È ciò che ferma la macchina: se dalla cella non esce niente, nessuno fa partire il passo successivo.

### I pezzi

| Pezzo | Quanti | A che cosa serve |
|---|---|---|
| `memory` | 8 | una per cella: conserva il treno |
| `fsm` | 8 | una per cella: "la testina è qui?" |
| `detector` | 2 | uno riconosce i treni da 1, l'altro quelli da 2 |
| raccordo | 7 | `symbol`, `pen`, `move`, `halt` e tre senza etichetta |

In tutto 151 neuroni e 304 sinapsi. I due `detector` sono quello del capitolo 6 con le soglie cambiate: 1 e 2 per riconoscere un solo spike, 2 e 3 per riconoscerne due.

Nel tornello di ogni cella "aperto" significa "la testina è qui": è il neurone `head1`, `head2` e così via. La moneta è l'arrivo della testina, la spinta è l'ordine di andarsene.

### Un ciclo, passo per passo

Il nastro del file è `1 0 1 1 0`. Ecco la prima cella, che contiene 1, cioè due spike.

| Passo | Che cosa succede |
|---|---|
| 0–1 | gli stimoli scrivono il nastro nelle memorie |
| 20 | la testina riceve l'ordine di entrare nella cella 1 |
| 22 | `head1` si accende, e parte la lettura della memoria |
| 26–27 | i due spike della cella passano da `symbol` verso i due `detector` |
| 39 | la finestra si chiude: scatta il `detector` da 2, l'altro tace |
| 40 | `pen` emette **un** solo spike, cioè il simbolo 0 |
| 41 | `write1` scrive nella cella 1 |
| 59 | `move`, 20 passi dopo la decisione |
| 61 | ultimo spike di `head1`: la testina se ne va |
| 64 | `head2` si accende, e si ricomincia |

### I tre trucchi

**Tutti ascoltano, uno solo obbedisce.** `pen` è collegato a tutte le celle, e così `move`. Ma il neurone `write` di ogni cella è un AND tra "arriva la penna" e "la testina è qui", quindi scrive una sola cella. Per `move` lo fa già il tornello: una spinta a tornello chiuso non ha effetto.

**La lettura ruotata non disturba.** La memoria viene letta in un punto qualsiasi del giro. Per la terza cella i due spike escono ai passi 117 e 126, a distanza 9 invece che 1. Il `detector` conta gli spike in una finestra di 10 passi, quindi riconosce comunque il simbolo. Per questo i cicli non durano tutti uguale: con questo nastro, tra 41 e 50 passi.

**Scrivere due spike con un segnale solo.** Quando legge 0, la macchina deve scrivere 1, cioè due spike. Il `detector` da 1 raggiunge `pen` per due strade: diretta, e attraverso un neurone in più, un passo dopo.

### Come si ferma

Nella cella vuota nessun `detector` scatta: niente scrittura e niente spostamento. La macchina è già ferma. Il neurone `halt` serve a **dirlo**:

- quando la testina arriva, si accende un latch, "sto aspettando un simbolo";
- appena un `detector` riconosce qualcosa, il latch si spegne;
- 30 passi dopo l'arrivo si controlla: se il latch è ancora acceso, `halt` spara.

Trenta passi bastano perché un simbolo viene riconosciuto sempre prima. E sono meno di un ciclo, quindi il controllo di una cella non si confonde con quello della successiva.

Nel file, `halt` spara al passo 284. Se il nastro è pieno, la testina esce dopo l'ottava cella e quel segnale fa sparare `halt` direttamente.

### Leggere il risultato

Dopo `halt` le memorie continuano a girare. Si guardano 10 passi qualsiasi e si contano gli spike di `cell1`–`cell8`: qui 1, 2, 1, 1, 2, 0, 0, 0, cioè `0 1 0 0 1` e tre vuoti. È il nastro iniziale invertito.

### È davvero una macchina di Turing?

Quella teorica ha un nastro infinito. Questa ha 8 celle, quindi un numero finito di stati: a rigore è un automa finito. Vale per qualunque rete finita di questo modello, e anche per ogni computer reale. Quello che mostra è il *meccanismo*: nastro, testina e controllo separati. Per un nastro più lungo si aggiungono celle, senza toccare il resto.

---

## 9. Trovare un errore in un circuito

Un metodo che funziona quasi sempre, risalendo dall'effetto alla causa:

1. **Trova il primo passo sbagliato.** Nel raster, cerca la prima colonna che non è come te l'aspettavi. Gli errori successivi di solito sono conseguenze.
2. **Cliccala.** La simulazione torna lì.
3. **Se ha sparato e non doveva**, seleziona il neurone e leggi "Perché ha sparato". Uno dei termini non dovrebbe esserci: passa al neurone da cui viene.
4. **Se non ha sparato e doveva**, guarda il grafico del potenziale. Di solito è uno di questi casi:

| Che cosa si vede | Causa probabile |
|---|---|
| Il potenziale si ferma poco sotto la soglia | soglia troppo alta, o manca un ingresso |
| Due gradini in passi diversi invece di uno | due segnali fuori sincrono: controlla i ritardi |
| Il potenziale resta a zero | è inibito nello stesso passo, o è refrattario |
| Parte già da 1 o più | residuo di un giro precedente: serve perdita, o un azzeramento |

5. **Prova l'ipotesi** con un impulso (doppio clic) su un neurone scelto da te, tornando prima al passo giusto.

Dopo una modifica che cambia il calcolo il raster si svuota. Se vuoi confrontare prima e dopo, annota i passi che ti interessano.

---

## 10. Il formato dei file

Un file `.hxn` è testo JSON:

```json
{
  "format": "hexaxon",
  "version": 1,
  "neurons": [
    {"id": 1, "q": 0, "r": 0, "label": "in", "threshold": 1, "refractory": 0, "leak": 0, "stimulus": [0, 1, 2]}
  ],
  "synapses": [
    {"from": 1, "to": 1, "weight": 1, "delay": 1}
  ]
}
```

- Le sinapsi indicano i neuroni con l'**id**, non con l'etichetta: le etichette possono ripetersi o mancare.
- `q` e `r` sono coordinate sulla griglia esagonale. Il centro sta in `x = q + r/2`, `y = r · √3/2`, con y verso il basso. I sei vicini di un punto si ottengono sommando (1,0), (0,1), (−1,1), (−1,0), (0,−1), (1,−1).
- In lettura i campi con un default si possono omettere. In scrittura ci sono sempre tutti, quindi un file riscritto senza modifiche resta identico.
- Un campo sconosciuto è un **errore**: così un refuso come `treshold` non passa inosservato. Se il file non è valido, il messaggio dice quale elemento è sbagliato e il circuito aperto non cambia.

Copia e incolla usano questo stesso testo: puoi incollare un pezzo di circuito in un editor e viceversa.

---

## 11. Com'è fatto il programma

Il codice è diviso in strati. Ognuno conosce solo quelli sotto:

```
main + desktop/browser    finestra, file, appunti
        │
       ui                 disegna, legge mouse e tastiera
        │
       app                lo stato e le azioni che lo cambiano
        │
      core                circuito, simulazione, file
```

La regola è fatta rispettare dalla compilazione: `core` e `app` non sono collegati alle librerie grafiche, quindi non possono usarle nemmeno per sbaglio. Il vantaggio è che quasi tutto si prova **senza aprire una finestra**.

I dati attraversano tre forme:

```
file .hxn  ──lettura──►  Circuit  ──compile──►  Network  ──►  Simulator
                         ciò che si disegna     ciò che       lo stato
                         e si salva             si calcola    nel tempo
```

`Circuit` è comodo da modificare: id stabili, posizioni, etichette. `Network` è comoda da calcolare: indici consecutivi, vettori compatti, niente posizioni.

Tenerle separate dà gratis una regola dell'interfaccia. Dopo ogni modifica si ricompila e si confronta la nuova `Network` con la vecchia. Se sono uguali è cambiato solo il disegno, e la simulazione prosegue. Se sono diverse, riparte. Non serve un elenco di quali modifiche contano.

---

## 12. Il motore

Il motore sta in `src/core/simulator.cpp`: circa 60 righe, che conviene leggere per intero.

### Le sinapsi in fila

`Network` conserva le sinapsi in vettori paralleli, **ordinate per neurone di partenza**. `firstSynapse[i]` dice dove cominciano quelle del neurone `i`, e quelle del successivo dicono dove finiscono:

```
firstSynapse = [0, 2, 2, 5]
neurone 0 → sinapsi 0, 1      neurone 1 → nessuna      neurone 2 → sinapsi 2, 3, 4
```

È uno schema noto come CSR. Quando un neurone spara, le sue sinapsi sono una accanto all'altra in memoria. Chi non spara non costa niente.

### Gli spike in viaggio

Dove stanno gli spike che devono ancora arrivare? In un **buffer circolare**: una tabella con una riga per ogni passo futuro, lunga quanto il ritardo massimo più uno. Ogni casella contiene la somma dei pesi che arriveranno a quel neurone in quel passo.

- Uno spike con ritardo 3 somma subito il suo peso nella riga "fra 3 passi".
- A ogni passo si legge la riga corrente, si usa e si azzera. Quella riga diventa la più lontana nel futuro.

Non esiste quindi un elenco di spike in volo, solo somme già pronte. È corretto perché il modello somma comunque tutti gli ingressi prima di decidere.

### Un passo, nel codice

`Simulator::step()` fa quattro cose:

1. aggiunge gli stimoli e gli impulsi manuali alla riga corrente;
2. per ogni neurone chiama `advance()`, che contiene **tutta** la regola del capitolo 2;
3. azzera la riga;
4. per ogni neurone che ha sparato, somma i pesi delle sue sinapsi nelle righe future.

`advance()` è una funzione a sé perché la usa anche il grafico del potenziale: così i due non possono divergere.

### Precisione e velocità

La somma degli ingressi è a 64 bit, perché migliaia di sinapsi con peso fino a un milione supererebbero i 32. Potenziale e refrattarietà restano a 32 bit.

Il costo di un passo è proporzionale ai neuroni più le sinapsi di chi ha sparato. Con 10.000 neuroni e 100.000 sinapsi il motore fa migliaia di passi al secondo, su un solo thread e senza GPU.

---

## 13. Lo stato e le azioni

### Un giro completo

Tutto il programma sta in un solo oggetto, `AppState`: circuito, selezione, cronologia, simulazione, camera, messaggi. Una sola funzione può cambiarlo, `update()`:

```
AppState ──► la UI lo legge e disegna ──► Action ──► update() ──► AppState nuovo
```

L'interfaccia **non modifica mai** lo stato. Quando fai qualcosa, accoda una `Action` che descrive ciò che vuoi: `AddNeuron`, `SetThreshold`, `Undo`. Finito il disegno, `update()` applica le azioni in ordine. Lo schema si chiama Model–View–Update.

Il guadagno è nei test: un'intera sessione di lavoro è un elenco di azioni seguito da un controllo. Le macchine composte in `examples/` sono nate così: `tests/app/composed.cpp` costruisce la macchina di Turing con le stesse azioni che faresti tu con il mouse.

### Una modifica, dall'inizio alla fine

Trascini un neurone di due posti:

1. Mentre trascini, `ui` calcola il circuito che **risulterebbe** (`withMove`) e disegna quello: il neurone e le sue sinapsi appaiono già nel posto nuovo. Lo stato non cambia.
2. Al rilascio accoda una sola azione, `MoveSelection`.
3. `update()` chiama la **stessa** `withMove`. Per questo l'anteprima non può mentire.
4. `change()` controlla che il risultato sia valido. Se il posto è occupato si ferma qui, con un messaggio.
5. Il circuito precedente finisce nella cronologia, il nuovo prende il suo posto.
6. Si ricompila e si decide se la simulazione prosegue o riparte.

### Annulla

La cronologia conserva **copie intere** del circuito, al massimo 100. Sembra uno spreco, ma un circuito tipico pesa pochi KB. In cambio non esiste codice per "disfare" ogni operazione, quindi non può essere sbagliato.

### Tornare a un passo

`Session` avvolge il simulatore e ne ricorda la storia. Per tornare al passo 31 non inverte i calcoli: ricrea la rete e la riesegue da zero fino a 31, ripetendo gli impulsi manuali. Il risultato è identico perché il modello è deterministico. Se il passo è lontano, il lavoro si divide su più fotogrammi e l'app resta reattiva.

Per il grafico del potenziale conserva gli spike di ogni passo e una copia dello stato ogni 100. Il potenziale di un neurone si ricalcola partendo dalla copia più vicina.

### Il tempo reale

A ogni fotogramma `tick()` esegue i passi dovuti alla velocità scelta, per al massimo 8 millisecondi. Se il computer non tiene il passo, il ritardo accumulato viene scartato: la simulazione rallenta, ma non salta passi e non blocca la finestra.

---

## 14. L'interfaccia

L'interfaccia usa **Dear ImGui**, che ridisegna tutto a ogni fotogramma. Non esistono pulsanti "da aggiornare": ogni volta si legge lo stato e si disegna da capo.

C'è una funzione per ogni zona: `drawToolbar`, `drawCanvas`, `drawRaster`, `drawInspector`. Ciò che riguarda solo il gesto in corso, come un trascinamento a metà o il testo che stai scrivendo, sta in `UiState`, separato dallo stato vero.

**La geometria è a parte.** `geometry.cpp` decide da quale lato esce una sinapsi, che curva fa e che cosa c'è sotto il mouse. Sono funzioni pure, che non disegnano nulla e quindi si provano da sole. Il risultato si calcola una volta per ogni versione del circuito e si riusa.

**La camera** ha un centro e una scala. Due funzioni, `toScreen` e `toPlane`, convertono tra il piano della griglia e i pixel.

**I dettagli svaniscono da lontano.** Rimpicciolendo spariscono etichette e puntini. Da molto lontano, o con più di 5.000 sinapsi visibili, le sinapsi diventano linee semplici.

---

## 15. Desktop e browser

`main.cpp` è uguale ovunque. Ciò che dipende dal sistema sta dietro `platform.h`, realizzato due volte: `desktop.cpp` e `browser.cpp`.

| | Desktop | Browser |
|---|---|---|
| Finestra e grafica | GLFW, OpenGL 3.0 | adattamento di GLFW, WebGL 2 |
| Aprire e salvare | finestre di sistema, tramite il portale | si carica e si scarica un file |
| Ciclo dei fotogrammi | un ciclo nel programma | lo chiama la pagina |
| Motore | codice nativo | WebAssembly |

Nel browser i file passano da una piccola memoria interna alla pagina: per il resto del programma sono file normali.

```
emcmake cmake --preset web && cmake --build --preset web
python3 -m http.server -d build/web/site
```

La GPU serve solo a disegnare. La simulazione gira sempre sulla CPU.

---

## 16. Come sappiamo che è giusto

**Due implementazioni indipendenti.** `tools/reference_model.py` è la traduzione letterale di `MODEL.md` in Python: lenta e senza ottimizzazioni. Ha prodotto le tracce in `tests/golden/`: spike, potenziali e refrattarietà a ogni passo. Il motore C++ deve riprodurle esattamente.

**Proprietà del modello.** Su reti casuali si verifica ciò che deve valere sempre:

- **limitatezza**: il potenziale sta sempre tra 0 e θ − 1;
- **invarianza nel tempo**: spostando gli stimoli di k passi, tutto si sposta di k passi;
- **indipendenza dall'ordine**: elencare neuroni e sinapsi in un altro ordine non cambia nulla;
- **ritardo come catena**: l'equivalenza del capitolo 3;
- **scala**: moltiplicando soglia, perdita e pesi in ingresso per lo stesso numero, il risultato non cambia;
- **quiete**: senza stimoli non succede mai niente.

**Prove complete, dove si può.** La rete di ordinamento è provata su tutte le 14.641 combinazioni di treni, la macchina di Turing su tutti i 511 nastri da 0 a 8 bit.

**Interfaccia.** Mouse e tastiera sono simulati con eventi, senza finestra: i test creano neuroni, trascinano, copiano e cercano come farebbe una persona.

La versione `debug` include controlli sulla memoria e sui comportamenti indefiniti. Gli stessi test girano anche in WebAssembly.

```
cmake --preset debug && cmake --build --preset debug
ctest --preset debug
python3 tools/reference_model.py --check
```

---

## 17. Esercizi

Provali nell'app prima di leggere le soluzioni.

1. Con una sola sinapsi e un neurone, fai uscire uno spike ogni tre in ingresso.
2. Cambia `detector` perché riconosca treni da 3 spike.
3. Cambia `generator` perché emetta treni di 4 spike ogni 12 passi.
4. Costruisci uno **XOR**: `x` spara se arriva uno solo tra `a` e `b`, non se arrivano insieme.
5. In `ring`, metti su `in` gli stimoli 0 e 6. Quanti spike girano? Perché?
6. In `detector`, porta la refrattarietà di `end` a 0. Quando si vede l'errore?
7. In `turing`, scrivi il nastro `0 0 1` e prevedi il valore finale di ogni cella prima di avviare.
8. Senza provare: che cosa succede in `turing` se nel mezzo del nastro lasci una cella vuota?

<details>
<summary><b>Soluzioni</b></summary>

1. Soglia 3, perdita 0, peso 1. Il potenziale fa da contatore.
2. Soglia 3 per `ge` e 4 per `gt`. Il resto non cambia.
3. Soglia di `clock` a 12, ritardo `clock` → `stop` a 4.
4. Quattro sinapsi incrociate e un OR: `a`→`p` (+1), `b`→`p` (−1), `b`→`q` (+1), `a`→`q` (−1), poi `p`→`x` e `q`→`x`. Tutti con soglia 1. `p` significa "a senza b", `q` "b senza a". È l'inizio di `comparator`.
5. Uno solo. L'anello è lungo 6: il primo spike ha fatto un giro esatto quando entra il secondo. Arrivano insieme a `r1`, che spara una volta.
6. Non con un treno solo. Dopo la prima finestra in `end` resta un 1, quindi la finestra successiva si chiude un passo prima. Dal secondo treno in poi la risposta arriva in anticipo di un passo, ed è **sbagliata** se il treno ha uno spike proprio nell'ultimo passo della finestra, cioè 9 passi dopo il primo: quello spike non viene contato in tempo.
7. Le celle finiscono con 2, 2 e 1 spike per giro, cioè `1 1 0`; le altre restano vuote.
8. La macchina si ferma lì: per lei il vuoto è la fine del nastro. Le celle dopo il vuoto restano com'erano.

</details>

---

## 18. Percorso di lettura del codice

Sono circa 4.400 righe. In quest'ordine ogni file usa solo cose già viste:

| | File | Che cosa cercare |
|---|---|---|
| 1 | `src/core/circuit.h` | i dati: `Neuron`, `Synapse`, `Circuit` |
| 2 | `tools/reference_model.py`, funzione `simulate` | il modello in venti righe |
| 3 | `src/core/network.h` e `.cpp` | da `Circuit` a `Network` |
| 4 | `src/core/simulator.h` e `.cpp` | `advance()` e `step()` |
| 5 | `src/app/edit.h` e `.cpp` | le modifiche come funzioni pure, e la regola dei contatti |
| 6 | `src/app/state.h` | tutte le azioni: l'elenco di ciò che l'app sa fare |
| 7 | `src/app/state.cpp` | `change()`, `replaceCircuit()`, `tick()` |
| 8 | `src/app/session.h` e `.cpp` | storia, ritorno a un passo, cause di uno spike |
| 9 | `tests/app/composed.cpp` | come nasce la macchina di Turing |
| 10 | `src/ui/geometry.h`, poi il resto di `ui/` | il disegno e i gesti |
| 11 | `src/main.cpp`, `src/platform.h` | come si tiene insieme tutto |

I test sono una buona seconda lettura: i titoli dicono in una frase che cosa deve fare il programma.

---

## 19. Glossario

| Termine | Significato |
|---|---|
| **AND, OR** | neurone che spara se arrivano tutti gli ingressi insieme, o almeno uno |
| **Azione** | descrizione di ciò che l'utente vuole, applicata da `update()` |
| **Contatto** | sinapsi tra due neuroni confinanti, disegnata come un ponte |
| **Finestra** | intervallo di durata fissa in cui qualcosa è permesso; un treno ne occupa una di 10 passi |
| **Latch** | neurone collegato a sé stesso, che resta acceso finché non viene spento |
| **Passo** | unità di tempo della simulazione |
| **Perdita (λ)** | potenziale che svanisce a ogni passo |
| **Peso** | quanto uno spike aggiunge o toglie al potenziale di chi lo riceve |
| **Potenziale (v)** | ciò che il neurone ha accumulato, sempre tra 0 e θ − 1 |
| **Raster** | tabella di chi ha sparato e quando |
| **Refrattarietà (R)** | passi in cui un neurone ignora tutto dopo aver sparato |
| **Residuo (ρ)** | passi di refrattarietà che mancano |
| **Ritardo** | passi che uno spike impiega ad attraversare una sinapsi |
| **Soglia (θ)** | potenziale a cui il neurone spara |
| **Spike** | l'impulso, unico segnale del sistema |
| **Stimolo** | istanti in cui un neurone riceve un impulso dall'esterno |
| **Traccia golden** | risultato di riferimento con cui si confronta il motore |
| **Treno** | gruppo di spike che rappresenta un numero |
