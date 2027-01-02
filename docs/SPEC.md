# Specifiche

## Che cos'è Hexaxon

Un'applicazione desktop per progettare a mano piccoli circuiti di neuroni a spike e vederli funzionare, come un CAD elettronico con il simulatore incorporato.

Chi la usa disegna una rete su una griglia esagonale, la avvia, guarda passare gli spike, capisce perché non fa quello che voleva e la corregge. Tutto il resto è secondario rispetto a questo ciclo.

**La versione 1.0 è raggiunta quando** con Hexaxon si costruisce, si salva e si fa girare una macchina di Turing che inverte bit, senza mai modificare un file a mano.

## Principi

1. **Esattezza.** Stesso circuito, stesso raster, sempre. La semantica è in `MODEL.md`.
2. **Un solo modo di fare ogni cosa.** Una nuova funzione entra solo se il ciclo disegna–avvia–correggi ne ha bisogno.
3. **Il disegno non cambia il calcolo.** Conta solo l'elenco delle sinapsi. La vicinanza può creare una sinapsi mentre si disegna, ma poi quella sinapsi è un dato come gli altri, scritto nel file.
4. **Reti a misura d'uomo.** Fluida fino a 10.000 neuroni e 100.000 sinapsi; l'uso tipico è sotto i 500 neuroni.

## Canvas

Riferimenti visivi: `canvas.png` e `contacts.png`. Valgono per forme, colori e disposizione, non per i pixel esatti.

- **Griglia** di puntini ai vertici di un reticolo di triangoli equilateri. Ogni punto ha 6 vicini alla stessa distanza. Coordinate assiali intere (q, r); centro in x = q + r/2, y = r·√3/2, con y verso il basso.
- **Neurone**: esagono con un vertice in alto, centrato su un punto; al più uno per punto. Apotema 0,35 volte il passo. I 6 lati guardano i 6 vicini.
- **Dentro il neurone**: la soglia e, sopra, l'etichetta se c'è. Le etichette lunghe sono troncate e si leggono per intero passando sopra col mouse.
- **Porte**: i lati sono i punti di attacco delle sinapsi. Il lato lo sceglie il programma, il più vicino alla direzione dell'altro neurone. L'utente non sceglie porte e non traccia percorsi.
- **Sinapsi tra neuroni non confinanti**: curva che esce ed entra perpendicolare ai lati. Eccitatoria blu con freccia, inibitoria arancione con barretta: si distinguono anche senza colore. Il peso è scritto se diverso da ±1, il ritardo se diverso da 1 (`d9`).
- **Più sinapsi tra gli stessi due neuroni**, andata e ritorno o ritardi diversi nello stesso verso: le curve si affiancano, ognuna con la sua scritta. Ogni verso tiene la propria destra. Se sono più di due si aprono a ventaglio, e solo allora non sono perpendicolari ai lati.
- **Autosinapsi**: arco di cerchio su due lati adiacenti liberi, con peso e ritardo scritti all'esterno. Se sono due, stanno su lati diversi; da tre in su si disegna un arco solo con il loro numero, come per i ponti.
- **In simulazione**: il riempimento dal basso mostra v/θ; chi spara è pieno, in una sfumatura più chiara dello stesso colore (non gialla come in `canvas.png`); un neurone refrattario è attenuato. Una sinapsi che trasporta uno spike prende una sfumatura più chiara del suo colore, per tanti passi quanto è il ritardo, a partire da quello dello spike. La luce è costante, senza dissolvenze né parti in movimento: così una sinapsi usata a ogni passo resta accesa invece di sfarfallare.
- La camera fa pan e zoom verso il cursore. Quando si riduce molto, etichette e puntini svaniscono. Da molto lontano, o con più di 5.000 sinapsi visibili, le sinapsi diventano linee sottili, che non si illuminano.

## Contatti

Due neuroni confinanti con una sinapsi si disegnano **attaccati**: un ponte colorato riempie il vuoto tra i due lati. Se tra loro non c'è una sinapsi, il vuoto resta. Quindi attaccati significa collegati, sempre e solo.

- **Aspetto del ponte**: punta verso l'arrivo se eccitatoria, barretta sul lato d'arrivo se inibitoria. Peso e ritardo, se diversi da ±1 e 1, stanno sul ponte. Con andata e ritorno il ponte si divide in due corsie.
- **Più sinapsi nello stesso verso**: fino a due per verso ognuna ha la sua corsia, quindi al massimo quattro. Da tre in su quel verso ha un ponte solo, con scritto quante sono (`×3`): grigio con la punta se ci sono sia eccitatorie sia inibitorie, acceso se almeno una trasporta uno spike. Un clic le seleziona tutte. Dove peso e ritardo non ci stanno, con tre o quattro corsie o con il numero, si leggono passando sopra col mouse.
- **Collegamento automatico**: quando un neurone creato, spostato, incollato o inserito diventa confinante con un altro, nasce una sinapsi con peso 1 e ritardo 1.
- **Verso**: dal neurone creato prima a quello creato dopo, cioè dall'id minore al maggiore, da qualunque lato si trovino. Posando i neuroni uno dopo l'altro il segnale segue l'ordine in cui si disegna; un neurone nuovo riceve da tutti i vicini. Vale anche per spostamenti e incolla: i neuroni incollati sono i più recenti. In `contacts.png` il riquadro "Regola di default" mostra la regola precedente e non vale più.
- **Quando non scatta**: se tra i due esiste già una sinapsi in qualunque verso, se erano già confinanti prima del gesto, o tenendo premuto Ctrl. Aprire un file non crea mai sinapsi.
- **Anteprima**: durante il gesto, i ponti che nascerebbero appaiono tratteggiati.
- **Allontanare** un neurone non elimina la sinapsi: il ponte diventa una curva, con gli stessi peso e ritardo. Riavvicinandolo torna ponte.
- Gesto e sinapsi nate dal gesto formano un solo annulla.

## Modifica

| Gesto | Effetto |
|---|---|
| doppio clic su un punto vuoto | crea un neurone |
| `D`, o il pulsante Disegna | attiva e disattiva la modalità Disegna; anche Esc la disattiva |
| doppio clic su un neurone | lo seleziona e gli manda un impulso, come `S` |
| trascinare dal bordo di un neurone a un altro (o a sé stesso) | crea una sinapsi eccitatoria di peso 1, con il primo ritardo libero tra quei due neuroni in quel verso: 1 se non ce ne sono altre. Il bordo è la metà esterna del neurone più una striscia attorno; si illumina quando il mouse ci passa |
| lo stesso con Alt | crea una sinapsi inibitoria di peso −1 |
| clic, Shift+clic, rettangolo dal vuoto | seleziona |
| trascinare il corpo di un neurone | sposta la selezione, agganciata ai punti; se il neurone non è selezionato, prima seleziona solo lui. Durante il gesto i neuroni e le loro sinapsi si vedono già nel posto nuovo, con il contorno rosso se è occupato |
| clic su una sinapsi, curva o ponte | la seleziona |
| ← e → | con un solo elemento selezionato, selezionano il precedente e il successivo: prima i neuroni, poi le sinapsi, nell'ordine del circuito e ricominciando da capo. La vista si sposta solo se l'elemento è fuori dal canvas |
| `R` | inverte il verso delle sinapsi selezionate |
| Ctrl mentre si crea, si rilascia o si incolla | niente collegamento automatico |
| Canc | elimina la selezione e le sinapsi collegate |
| Ctrl+Z, Ctrl+Shift+Z | annulla, ripeti |
| Ctrl+C, Ctrl+V, Ctrl+D | copia, incolla, duplica: la copia segue il cursore e si posa con un clic; Esc la abbandona |
| Ctrl+F | cerca un neurone per etichetta |
| tasto centrale o Spazio+trascina; rotella | pan; zoom |

**Modalità Disegna**: un neurone più chiaro segue il mouse, agganciato ai punti liberi, con i ponti che nascerebbero, e un clic lo crea. Un punto libero vince su una curva che ci passa sopra. Il doppio clic vale come due clic, quindi non manda impulsi. Gli altri gesti non cambiano: trascinare dal vuoto seleziona sempre a rettangolo.

**Modalità corrente**: un'etichetta in basso a sinistra nel canvas dice sempre che cosa fa un clic: Selezione, Disegna oppure Posa, mentre una copia o un circuito inserito segue il cursore. Fuori da Selezione è evidenziata.

I **menu** raccolgono gli stessi comandi: File (nuovo, apri, inserisci circuito, salva, salva con nome: Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S), Modifica (annulla, ripeti, copia, incolla, duplica, trova, disegna, inverti, elimina) e Vista (adatta, che inquadra tutto il circuito).

**Copia** mette negli appunti di sistema i neuroni selezionati e le sinapsi tra loro, come testo `.hxn`: si può incollare in un altro file, anche in un'altra finestra. **Inserisci circuito…** fa lo stesso con il contenuto di un file. Etichette, parametri e stimoli restano uguali; gli id sono nuovi. I neuroni posati diventano la selezione.

**Trova** apre un campo sul canvas: mentre si scrive viene selezionato e centrato il primo neurone la cui etichetta contiene il testo, senza distinguere le maiuscole. Invio passa al successivo, Esc chiude.

L'**ispettore** a destra mostra e modifica i campi della selezione. Con più elementi selezionati, una modifica vale per tutti. Uno spostamento o un incolla che finirebbe su punti occupati non viene eseguito. Lo stesso vale per `R` o per un ritardo cambiato, se tra quei due neuroni ne esiste già una nello stesso verso e con lo stesso ritardo: un messaggio lo dice.

Se sono selezionate più sinapsi tra gli stessi due neuroni, l'ispettore le elenca una per una, con ritardo e peso: un clic su una riga seleziona solo quella.

## Simulazione

- Comandi: avvia, pausa, passo, azzera. Velocità da 1 passo al secondo a "massima", scelta da un menu: 1, 2, 5, 10, 20, 50, 100, 1000, massima. All'avvio 10.
- Si può modificare il circuito in qualunque momento. Se la modifica cambia il calcolo, la simulazione torna a prima di t = 0 e, se era in corsa, riparte da sola; se cambia solo il disegno, prosegue.
- `S` manda un impulso ai neuroni selezionati, il doppio clic a quello cliccato, con effetto al passo successivo. Vale solo per la sessione in corso: gli stimoli permanenti si scrivono nell'ispettore.
- Un impulso manuale in attesa si vede subito: un anello dentro il neurone, del colore dello spike (scuro se il neurone ha appena sparato), e la voce "Impulso" nell'ispettore, con il passo in cui arriverà. Spariscono a quel passo, che il neurone spari o no, oppure quando la simulazione torna a prima di t = 0. Tornando indietro nel raster ricompaiono.
- Il **raster** in basso ha una riga per neurone osservato e una colonna per passo. Con due o più neuroni selezionati si osservano quelli; altrimenti tutti i neuroni con etichetta, più quello selezionato, che è in evidenza.
- Il raster segue la simulazione e conserva gli ultimi 10.000 passi: la rotella scorre nel tempo, Maiusc+rotella tra le righe.
- Un clic su un passo mette in pausa e riporta la simulazione a quel passo, rieseguendola da zero con gli stessi impulsi manuali. I passi successivi restano, attenuati, e si possono cliccare. Un nuovo impulso dato nel passato li cancella; Azzera cancella tutto.
- Con un solo neurone selezionato, sotto il raster c'è il **grafico del suo potenziale**, con le stesse colonne e la soglia. Al passo dello spike mostra il valore raggiunto prima di tornare a zero.
- Se il neurone selezionato ha appena sparato, l'ispettore elenca le **cause**: potenziale rimasto, stimolo o impulso, e ogni sinapsi da cui è arrivato uno spike, con peso e passo di partenza.

## File

Estensione `.hxn`, JSON leggibile. Esempi in `examples/`.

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

- `id` interi positivi, unici, mai riassegnati. In lettura i campi omessi prendono il default di `MODEL.md`; `id`, `q`, `r`, `from`, `to` sono obbligatori.
- Limiti non fissati da `MODEL.md`: `id` fino a 2³¹ − 1, `q` e `r` tra −10⁶ e 10⁶, istanti di `stimulus` da 0 a 2³¹ − 1, in ordine crescente e senza doppioni.
- `format`, `version`, `neurons` e `synapses` sono obbligatori. Un campo sconosciuto è un errore, così un refuso non passa inosservato.
- Un file non valido (campo fuori intervallo, id o posizione doppi, sinapsi verso un neurone inesistente o ripetuta con lo stesso ritardo, versione sconosciuta) non viene aperto. Il messaggio dice quale elemento è sbagliato e il circuito corrente resta intatto.
- Aprire e salvare senza modifiche produce lo stesso contenuto. Si scrive sempre nella forma degli esempi, con tutti i campi espliciti: un file già in questa forma resta identico byte per byte.
- Lo stato della simulazione non si salva: basta rieseguirla.
- `hexaxon file.hxn` apre il file all'avvio. Se non è valido la finestra si apre con il circuito vuoto e il messaggio d'errore.

## Circuiti composti

`sorting` e `turing` in `examples/` non vengono dallo script di riferimento: li compone `tests/app/composed.cpp` con le azioni dell'editor, inserendo gli altri esempi. Hanno etichetta solo i neuroni da guardare.

- **`sorting`** (64 neuroni, 5 `comparator`): quattro treni compatti che partono insieme su `in1`–`in4` escono da `out1`–`out4`, dal più corto al più lungo, 42 passi dopo.
- **`turing`** (151 neuroni: 8 `memory`, 8 `fsm`, 2 `detector` e 7 di raccordo): inverte i bit di un nastro di 8 celle, da sinistra a destra, e si ferma sulla prima cella vuota o oltre l'ultima. Il nastro si scrive con gli stimoli di `write1`–`write8`: nessuno per vuoto, `0` per 0, `0, 1` per 1. In ogni giro di 10 passi `cell1`–`cell8` sparano 0, 1 o 2 volte, con lo stesso significato. `head1`–`head8` mostrano la testina; `halt` spara una volta quando la macchina si ferma.

## Nel browser

La stessa applicazione gira in una pagina statica, in Firefox e Chromium recenti con WebGL 2, solo su computer. Cambia questo:

- **File**: Salva scarica ogni volta un file, Salva con nome chiede prima il nome. L'app non sa se lo scaricamento è andato a buon fine. Aprire un file ne legge una copia: l'originale non cambia.
- **Esempi**: un sottomenu di File apre i circuiti di `examples/`, inclusi nella pagina.
- **Appunti**: come sul desktop; Incolla dal menu può chiedere un permesso. La pagina deve stare su HTTPS o `localhost`.
- **Tastiera**: Ctrl+N è del browser, quindi Nuovo sta solo nel menu. Restano al browser anche i tasti funzione e le altre combinazioni che l'app non usa.
- **Chiudere la scheda** con modifiche non salvate fa comparire l'avviso del browser.

## Fuori dalla 1.0

Apprendimento e plasticità, induzione automatica di circuiti, GPU, moduli gerarchici, percorsi delle sinapsi disegnati a mano, plugin, scripting, temi. Le idee rimandate stanno in fondo a `ROADMAP.md`.
