#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "app/camera.h"
#include "app/edit.h"
#include "app/history.h"
#include "app/session.h"
#include "core/circuit.h"

namespace hexaxon {

inline constexpr int kMaximumSpeed = 0;  // as many steps as fit in a frame
inline constexpr std::array kSpeeds = {1, 2, 5, 10, 20, 50, 100, 1000, kMaximumSpeed};

// Commands that would lose unsaved changes.
enum class Leaving { New, Open, Quit };

enum class FileDialog { Open, Save, Insert };

struct AppState {
    Circuit circuit;
    std::uint64_t revision = 0;  // changes whenever the circuit does
    Selection selection;
    History history;
    std::optional<Circuit> placing;  // follows the cursor until placed, see centered()
    std::int32_t nextId = 1;  // ids are never reused

    std::filesystem::path path;  // empty if the circuit has never been saved
    Circuit saved;               // as it is in the file
    bool modified = false;       // circuit != saved
    std::string message;         // last error, in Italian; empty if none

    std::optional<Leaving> leaving;    // waiting for "save the changes?"
    std::filesystem::path opening;     // file to open then, empty to ask for it
    std::optional<FileDialog> dialog;  // main opens it and answers with an action
    bool quit = false;

    Session session{compile(Circuit{})};
    bool running = false;
    int speed = 10;           // steps per second, one of kSpeeds
    double pendingSteps = 0;  // part of the next step already elapsed, in [0, 1)

    Camera camera;
    bool autoFit = true;  // until the user moves the camera or edits the circuit
    Point fittedSize;     // canvas size the camera was last fitted to
};

// What the user wants.

// Files. New, open and quit ask first when there are unsaved changes.
struct Leave { Leaving how; std::filesystem::path path = {}; };  // Open: which file, if known
struct DiscardChanges {};  // answers to the question; the third is Save
struct StayHere {};
struct Save {};
struct SaveAs {};
struct OpenFile { std::filesystem::path path; };  // answers to a file dialog
struct SaveFile { std::filesystem::path path; };
struct CloseDialog { std::string error; };  // empty if cancelled by the user

// Editing. `connect` creates the contacts with the new neighbours.
struct AddNeuron { Hex position; bool connect; };
// With the shortest delay that no synapse between the two has yet.
struct AddSynapse { std::int32_t from; std::int32_t to; std::int32_t weight; };
struct MoveSelection { Hex offset; bool connect; };
struct DeleteSelection {};
struct ReverseSelection {};
// Pasted, duplicated or inserted neurons follow the cursor until Place.
struct Paste { std::string text; };  // a circuit in .hxn format, from the clipboard
struct Duplicate {};
struct Insert {};  // asks for a file
struct InsertFile { std::filesystem::path path; };
struct Place { Hex position; bool connect; };
struct CancelPlacing {};
struct Undo {};
struct Redo {};

// Fields of all the selected neurons or synapses.
struct SetLabel { std::string label; };
struct SetThreshold { std::int32_t value; };
struct SetRefractory { std::int32_t value; };
struct SetLeak { std::int32_t value; };
struct SetStimulus { std::vector<std::int32_t> times; };
struct SetWeight { std::int32_t value; };
struct SetDelay { std::int32_t value; };
struct RejectInput { std::string message; };  // the text typed in a field has no meaning

// Selection. `extend` keeps the rest and toggles the element.
struct SelectNeuron { std::int32_t id; bool extend; };
struct SelectSynapse { SynapseKey synapse; bool extend; };
// All the synapses from a neuron to another. `extend` removes them if they
// were all selected.
struct SelectParallel { std::int32_t from; std::int32_t to; bool extend; };
struct SelectArea { Point min; Point max; bool extend; };  // neurons with the center inside
struct ClearSelection {};
// The element after or before the only selected one. The camera moves if it is
// out of the canvas.
struct SelectNext { bool forward; Point canvasSize; };
// Selects a neuron by label and shows it: the first one, or the next after the
// selected one.
struct FindNeuron { std::string text; bool next; };

// Simulation.
struct Run {};
struct Pause {};
struct StepOnce {};
struct Reset {};
struct SetSpeed { int stepsPerSecond; };
struct PulseSelection {};
struct GoToStep { std::int64_t step; };  // one of the steps in the raster

// Camera.
struct PanCamera { Point pixels; };
struct ZoomCamera { double factor; Point cursor; };
struct ShowAll {};
struct FitCamera { Point canvasSize; };  // from the canvas, see needsFit

using Action = std::variant<Leave, DiscardChanges, StayHere, Save, SaveAs, OpenFile, SaveFile,
                            CloseDialog, AddNeuron, AddSynapse, MoveSelection, DeleteSelection,
                            ReverseSelection, Paste, Duplicate, Insert, InsertFile, Place,
                            CancelPlacing, FindNeuron, Undo, Redo, SetLabel, SetThreshold, SetRefractory,
                            SetLeak, SetStimulus, SetWeight, SetDelay, RejectInput, SelectNeuron,
                            SelectSynapse, SelectParallel, SelectArea, ClearSelection, SelectNext, Run, Pause,
                            StepOnce, Reset,
                            SetSpeed, PulseSelection, GoToStep, PanCamera, ZoomCamera, ShowAll, FitCamera>;
using ActionQueue = std::vector<Action>;

// The only function that changes the state on behalf of the user. An invalid
// action leaves everything as it was and sets a message.
void update(AppState& state, const Action& action);

// Neurons shown in the raster, by index: the selected ones if they are at least
// two, otherwise those with a label and the selected one.
std::vector<std::int32_t> observed(const AppState& state);

// Whether the canvas, being this large, should send FitCamera.
bool needsFit(const AppState& state, Point canvasSize);

// Runs the steps due after `seconds`, for at most 8 ms.
void tick(AppState& state, double seconds);

}  // namespace hexaxon
