# Modello matematico

Questo file è l'unica definizione del comportamento di una rete. Se codice e documento divergono, il codice è sbagliato. `tools/reference_model.py` ne è la traduzione letterale e genera le tracce in `tests/golden/`.

Il modello nasce dal prototipo eveNNt della tesi, ma non ne riproduce i risultati: le differenze sono in fondo.

## Definizione

Il tempo è discreto: t = 0, 1, 2, … Tutte le quantità sono intere.

**Neurone** i:

| Simbolo | Campo | Valori | Default | Significato |
|---|---|---|---|---|
| θᵢ | `threshold` | 1 … 10⁶ | 1 | potenziale a cui emette uno spike |
| Rᵢ | `refractory` | 0 … 10⁶ | 0 | passi dopo lo spike in cui ignora ogni ingresso |
| λᵢ | `leak` | 0 … θᵢ − 1 | 0 | potenziale perso a ogni passo |

**Sinapsi** j → i, al più una per ogni ritardo: tra gli stessi due neuroni, nello stesso verso, possono essercene più d'una se i ritardi sono tutti diversi. Con lo stesso ritardo sarebbero equivalenti a una sola, con la somma dei pesi. È ammessa j = i.

| Simbolo | Campo | Valori | Default | Significato |
|---|---|---|---|---|
| wⱼᵢ | `weight` | −10⁶ … 10⁶, mai 0 | 1 | positiva eccita, negativa inibisce |
| dⱼᵢ | `delay` | 1 … 1000 | 1 | passi che lo spike impiega ad arrivare |

**Stimolo**: per ogni neurone, un insieme di istanti (`stimulus`). In quegli istanti arriva dall'esterno un impulso pari a θᵢ. È corrente come tutta l'altra: un neurone refrattario la ignora, e un'inibizione simultanea può annullarla.

**Stato** di un neurone: potenziale vᵢ e refrattarietà residua ρᵢ. All'inizio vᵢ = 0, ρᵢ = 0, e nessuno spike è avvenuto prima di t = 0.

## Un passo

Al passo t, per ogni neurone, usando solo spike di passi precedenti:

```
I = Σ wⱼᵢ · sⱼ(t − dⱼᵢ)  +  θᵢ · [t ∈ stimulusᵢ]      somma su tutte le sinapsi entranti

se ρᵢ > 0:                                             refrattario
    sᵢ(t) = 0;  ρᵢ ← ρᵢ − 1;  vᵢ resta 0
altrimenti:
    u = max(0, max(0, vᵢ − λᵢ) + I)                    prima perde, poi integra
    se u ≥ θᵢ:  sᵢ(t) = 1;  vᵢ ← 0;  ρᵢ ← Rᵢ           spike
    altrimenti: sᵢ(t) = 0;  vᵢ ← u
```

Gli ingressi si sommano tutti prima di applicare il minimo a zero. La somma I va calcolata a 64 bit; v e ρ stanno in 32 bit.

## Proprietà

Sono garanzie del modello e vanno tenute come test su reti casuali.

- **P1 Buona definizione.** Ogni ritardo è almeno 1, quindi il passo t dipende solo dal passato: la traiettoria esiste ed è unica.
- **P2 Limitatezza.** Dopo ogni passo 0 ≤ v < θ, 0 ≤ ρ ≤ R, e v e ρ non sono mai entrambi positivi. Un neurone ha quindi θ + R stati possibili. Due suoi spike distano almeno R + 1 passi.
- **P3 Invarianza nel tempo.** Spostare tutti gli stimoli di k passi sposta tutto il raster di k passi.
- **P4 Indipendenza dall'ordine.** Riordinare neuroni e sinapsi non cambia nulla.
- **P5 Il ritardo è una scorciatoia.** Una sinapsi (w, d) equivale a una catena di d − 1 neuroni con θ = 1, chiusa da una sinapsi di peso w e ritardo 1.
- **P6 Scala.** Moltiplicare per k ≥ 1 intero θ, λ e tutti i pesi entranti di un neurone non cambia il raster.
- **P7 Perdita massima.** Con λ = θ − 1 il neurone non ricorda nulla: se non è refrattario, spara quando I ≥ θ. Con R = 0 è una porta a soglia di McCulloch–Pitts. Valori di λ più grandi sarebbero equivalenti, per questo sono esclusi. Se nell'editor si abbassa θ, λ si riduce a θ − 1 quando serve.
- **P8 Quiete.** Senza stimoli e senza spike in viaggio non nasce nessuno spike.

Da P2 segue che una rete finita, con stimoli finiti, ha un numero finito di stati e prima o poi diventa periodica: è un automa finito. Da P7 segue il verso opposto: con porte a soglia e ritardi si costruisce qualunque automa finito. L'universalità di Turing richiede quindi una rete (il nastro) che possa crescere senza limite.

## Scelte escluse

- **Reset sottrattivo** (v ← u − θ): conserva l'eccesso, ma v non è più limitato e si perde P2.
- **Potenziale di riposo**: è zero per tutti i neuroni e non si configura. Un valore diverso equivarrebbe a spostare lo zero, quindi sarebbe un parametro ridondante.
- **Potenziale negativo**: un'inibizione "a credito" non avrebbe un minimo naturale. Per bloccare un neurone nel tempo si usa un'inibizione ripetuta.
- **Pesi reali, rumore, plasticità**: fuori dal modello. Il determinismo esatto è un requisito.

## Differenze dal modello della tesi

Con λ = 0, d = 1 e riposo 0 le due dinamiche coincidono. Cambia questo:

| Tesi | Hexaxon | Motivo |
|---|---|---|
| refrattarietà codificata come potenziale negativo | contatore ρ separato | con riposo ≠ 0 gli 11 passi si rompono: con riposo 5, soglia 8 e refrattarietà 2 il neurone spara da solo dopo il primo spike; con riposo −5 e soglia −2 la refrattarietà non scatta mai |
| nessuna perdita | λ | senza perdita gli ingressi parziali restano per sempre. Nel modulo Rule 110 della tesi l'ingresso (1,0,0) lascia un residuo che falsa il calcolo successivo |
| ritardi fatti con catene di neuroni | d sulla sinapsi | stesso potere espressivo (P5), circuiti molto più piccoli |
| riposo configurabile | assente | ridondante |

## Circuiti d'esempio

Sono riprogettati su questo modello, non copiati dalla tesi. Un treno occupa una finestra di 10 passi a partire dal suo primo spike. Lo script di riferimento verifica ogni comportamento indicato.

| File | Cosa fa | Neuroni |
|---|---|---|
| `rule110` | 24 celle, una generazione ogni 2 passi: nel raster appare il disegno dell'automa | 46 |
| `detector` | `out` spara se e solo se il treno su `in` ha esattamente 5 spike (soglie di `ge` e `gt`: v e v + 1). Treni consecutivi: inizi distanti almeno 12 passi | 8 |
| `generator` | da `on` in poi, treni di 3 spike ogni 10 passi (ritardo `clock`→`stop` = lunghezza, soglia di `clock` = periodo); `off` spegne | 6 |
| `memory` | conserva un treno in un anello di 10 passi; `write` lo sostituisce, `read` lo emette in qualunque fase | 10 |
| `ring` | un treno lungo al massimo 6 passi circola in sei neuroni; `clear` lo cancella. Tutte le sinapsi sono contatti | 9 |
| `fsm` | tornello a due stati; eventi distanti almeno 2 passi | 6 |
| `comparator` | due treni compatti che partono insieme: il più corto esce da `min`, il più lungo da `max`. Confronti consecutivi: inizi distanti almeno 22 passi | 12 |
