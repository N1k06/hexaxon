# Hexaxon

Editor e simulatore di circuiti di neuroni a spike su griglia esagonale. C++20, Dear ImGui, Linux.

Il lavoro procede per fasi. La fase corrente è la prima non completata in `docs/ROADMAP.md`.

## Documenti

- `docs/ROADMAP.md`: leggilo all'inizio di ogni sessione.
- `docs/MODEL.md`: prima di toccare il motore.
- `docs/SPEC.md`, `docs/canvas.png` e `docs/contacts.png`: prima di toccare interfaccia o formato dei file.
- `docs/ARCHITECTURE.md`: prima di creare file, moduli o dipendenze.
- `docs/GUIDA.md` (modello e circuiti), `docs/MANUALE_TECNICO.md` (il codice) e `docs/GUASTI.md` (ricerca dei guasti): spiegazioni. Non sono normative: se divergono dagli altri documenti, valgono loro. Se cambi una funzione citata nel manuale o nei guasti, aggiornali.

Se due documenti si contraddicono, o la richiesta contraddice un documento, fermati e chiedi.

## Regole

- Lavora solo sulla fase corrente. Non anticipare funzioni, astrazioni o parametri delle fasi successive.
- Se manca una decisione, proponi l'opzione più semplice e chiedi prima di scriverla nel codice.
- Un'idea fuori fase va nel parcheggio della roadmap, in una riga.
- `core` e `app` non includono ImGui, GLFW o OpenGL. La UI non modifica lo stato: emette `Action`.
- Ogni comportamento di `core` e `app` ha un test. Per un bug, prima il test che fallisce.
- `tests/golden/` ed `examples/` sono generati da `tools/reference_model.py`, tranne `sorting.hxn` e `turing.hxn`, scritti da `compose_examples`: non modificarli per far passare un test. Se una traccia sembra sbagliata, segnalalo.
- `docs/MODEL.md` cambia solo su richiesta esplicita, insieme a `tools/reference_model.py`.
- Codice, identificatori e messaggi di commit in inglese. Interfaccia e documenti in italiano.
- Commit piccoli, uno per casella della roadmap quando possibile. Spunta la casella nello stesso commit.
- Non segnare una fase come completata: la prova manuale la fa Nicola.

## Comandi

Il primo configure scarica le librerie: serve la rete.

```
cmake --preset debug && cmake --build --preset debug
ctest --preset debug
./build/debug/hexaxon
python3 tools/reference_model.py --check
```

Versione web, con `emscripten` e `nodejs` installati; i test girano in Node:

```
emcmake cmake --preset web && cmake --build --preset web
ctest --preset web
python3 -m http.server -d build/web/site
```

`debug` include ASan e UBSan. Per la versione ottimizzata si usa `release` al posto di `debug`.
