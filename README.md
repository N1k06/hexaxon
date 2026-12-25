# Hexaxon

Disegna piccoli circuiti di neuroni a spike su una griglia esagonale, avviali e guarda che cosa fanno. È come un CAD elettronico con il simulatore incorporato, ma con i neuroni al posto delle porte logiche.

**[Provalo nel browser](https://n1k06.github.io/hexaxon/)**, senza installare nulla. Serve un computer con mouse o touchpad.

![Il circuito detector mentre conta gli spike in arrivo](docs/screenshot.png)

## Che cosa si può fare

- **Disegnare**: due neuroni messi vicini si collegano da soli; quelli lontani si collegano trascinando dal bordo.
- **Simulare**: un passo alla volta o di corsa. Si può modificare il circuito mentre gira.
- **Capire**: il raster mostra chi ha sparato e quando, si può tornare a un passo precedente, e per ogni spike si vede che cosa lo ha causato.
- **Comporre**: un circuito salvato si può inserire in un altro come un pezzo già pronto.

Il modello usa solo numeri interi e nessuna casualità: lo stesso circuito dà sempre lo stesso risultato, su qualunque computer.

## Per cominciare

1. Apri il [simulatore](https://n1k06.github.io/hexaxon/) e scegli **File → Esempi → fsm**: è un tornello, con una moneta che apre e una spinta che richiude.
2. Premi **Avvia** e osserva `locked` e `unlocked` che si danno il cambio.
3. Fai doppio clic su `coin` o su `push` per dare tu un impulso.

Tra gli esempi ci sono anche un contatore di spike, una memoria, un automa cellulare (Regola 110), una rete che ordina quattro numeri e una piccola **macchina di Turing** da 151 neuroni, che inverte i bit di un nastro.

## Compilare su Linux

Servono CMake 3.24 o successivo, Ninja, un compilatore C++20, `pkg-config` e i file di sviluppo di OpenGL, Wayland, X11 e D-Bus. Le altre librerie si scaricano da sole la prima volta.

```
cmake --preset release && cmake --build --preset release
./build/release/hexaxon examples/detector.hxn
```

Per eseguire i test:

```
ctest --preset release
```

La versione web si compila con [Emscripten](https://emscripten.org):

```
emcmake cmake --preset web && cmake --build --preset web
python3 -m http.server -d build/web/site
```

## Documentazione

| Documento | Per chi |
|---|---|
| [Guida](docs/GUIDA.md) | vuole capire il modello e i circuiti, dal singolo neurone alla macchina di Turing |
| [Manuale tecnico](docs/MANUALE_TECNICO.md) | vuole capire o modificare il codice |
| [Guida ai guasti](docs/GUASTI.md) | deve trovare un errore |
| [Modello](docs/MODEL.md), [specifiche](docs/SPEC.md), [architettura](docs/ARCHITECTURE.md) | cerca le definizioni esatte |

## Licenza

[MIT](LICENSE). I font DejaVu in `assets/fonts` hanno la [loro licenza](assets/fonts/LICENSE).
