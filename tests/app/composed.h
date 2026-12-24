#pragma once

#include "core/circuit.h"

// Circuits of phase 5, put together with the actions of the editor and the
// other files of examples/. compose_examples saves them there.
namespace hexaxon::test {

// Four trains on in1..in4 come out of out1..out4 from the shortest to the longest.
Circuit sortingNetwork();

// Inverts the bits of a tape of 8 cells and halts on the first blank one.
//
// A cell is a `memory` holding no spikes if blank, one for 0 and two for 1; the
// tape is written with the stimuli of write1..write8. An `fsm` per cell tells
// whether the head is there. Two `detector`s recognize the symbol and have the
// opposite one written.
Circuit turingMachine();

}  // namespace hexaxon::test
