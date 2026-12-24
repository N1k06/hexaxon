#include "core/hxn.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace hexaxon {

namespace {

using Json = nlohmann::json;

constexpr int kVersion = 1;

// Reads the fields of one JSON object and remembers the first error.
class Fields {
public:
    Fields(const Json& object, std::string element, std::string& error)
        : object_(object), element_(std::move(element)), error_(error) {
        if (!object_.is_object()) {
            fail("deve essere un oggetto");
        }
    }

    void allowOnly(std::initializer_list<std::string_view> names) {
        if (!ok()) return;
        for (const auto& [key, value] : object_.items()) {
            if (std::find(names.begin(), names.end(), key) == names.end()) {
                fail("campo sconosciuto \"" + key + "\"");
                return;
            }
        }
    }

    const Json* find(const char* name) {
        if (!ok()) return nullptr;
        const auto it = object_.find(name);
        return it == object_.end() ? nullptr : &*it;
    }

    const Json* require(const char* name) {
        const Json* value = find(name);
        if (!value) fail(std::string("manca il campo ") + name);
        return value;
    }

    void requireInt(const char* name, std::int32_t& out) {
        if (const Json* value = require(name)) toInt(*value, name, out);
    }

    void optionalInt(const char* name, std::int32_t& out) {
        if (const Json* value = find(name)) toInt(*value, name, out);
    }

    void optionalString(const char* name, std::string& out) {
        const Json* value = find(name);
        if (!value) return;
        if (!value->is_string()) {
            fail(std::string(name) + " deve essere un testo");
            return;
        }
        out = value->get<std::string>();
    }

    void optionalInts(const char* name, std::vector<std::int32_t>& out) {
        const Json* value = find(name);
        if (!value) return;
        if (!value->is_array()) {
            fail(std::string(name) + " deve essere una lista");
            return;
        }
        for (const Json& item : *value) {
            toInt(item, name, out.emplace_back());
        }
    }

    const Json* requireArray(const char* name) {
        const Json* value = require(name);
        if (value && !value->is_array()) {
            fail(std::string(name) + " deve essere una lista");
            return nullptr;
        }
        return value;
    }

    void fail(const std::string& message) {
        if (ok()) error_ = element_ + ": " + message;
    }

private:
    bool ok() const { return error_.empty(); }

    void toInt(const Json& value, const char* name, std::int32_t& out) {
        using Limits = std::numeric_limits<std::int32_t>;
        if (!value.is_number_integer()) {
            fail(std::string(name) + " deve essere un numero intero");
            return;
        }
        const bool tooBig = value.is_number_unsigned()
                                ? value.get<std::uint64_t>() > std::uint64_t{Limits::max()}
                                : value.get<std::int64_t>() > Limits::max();
        if (tooBig || (!value.is_number_unsigned() && value.get<std::int64_t>() < Limits::min())) {
            fail(std::string(name) + " " + value.dump() + " fuori intervallo");
            return;
        }
        out = value.get<std::int32_t>();
    }

    const Json& object_;
    std::string element_;
    std::string& error_;
};

Neuron readNeuron(const Json& json, std::size_t number, std::string& error) {
    Neuron neuron;
    Fields fields(json, "neurone n. " + std::to_string(number) + " del file", error);
    fields.allowOnly({"id", "q", "r", "label", "threshold", "refractory", "leak", "stimulus"});
    fields.requireInt("id", neuron.id);
    fields.requireInt("q", neuron.position.q);
    fields.requireInt("r", neuron.position.r);
    fields.optionalString("label", neuron.label);
    fields.optionalInt("threshold", neuron.threshold);
    fields.optionalInt("refractory", neuron.refractory);
    fields.optionalInt("leak", neuron.leak);
    fields.optionalInts("stimulus", neuron.stimulus);
    return neuron;
}

Synapse readSynapse(const Json& json, std::size_t number, std::string& error) {
    Synapse synapse;
    Fields fields(json, "sinapsi n. " + std::to_string(number) + " del file", error);
    fields.allowOnly({"from", "to", "weight", "delay"});
    fields.requireInt("from", synapse.from);
    fields.requireInt("to", synapse.to);
    fields.optionalInt("weight", synapse.weight);
    fields.optionalInt("delay", synapse.delay);
    return synapse;
}

std::string quoted(const std::string& text) {
    return Json(text).dump(-1, ' ', false, Json::error_handler_t::replace);
}

template <typename T, typename Format>
std::string formatRows(const std::vector<T>& items, Format format) {
    if (items.empty()) return "[]";
    std::string out = "[\n";
    for (std::size_t i = 0; i < items.size(); ++i) {
        out += "    " + format(items[i]) + (i + 1 < items.size() ? ",\n" : "\n");
    }
    return out + "  ]";
}

std::string formatNeuron(const Neuron& n) {
    std::string times;
    for (const std::int32_t t : n.stimulus) {
        times += (times.empty() ? "" : ", ") + std::to_string(t);
    }
    return "{\"id\": " + std::to_string(n.id) + ", \"q\": " + std::to_string(n.position.q) +
           ", \"r\": " + std::to_string(n.position.r) + ", \"label\": " + quoted(n.label) +
           ", \"threshold\": " + std::to_string(n.threshold) +
           ", \"refractory\": " + std::to_string(n.refractory) +
           ", \"leak\": " + std::to_string(n.leak) + ", \"stimulus\": [" + times + "]}";
}

std::string formatSynapse(const Synapse& s) {
    return "{\"from\": " + std::to_string(s.from) + ", \"to\": " + std::to_string(s.to) +
           ", \"weight\": " + std::to_string(s.weight) + ", \"delay\": " + std::to_string(s.delay) +
           "}";
}

}  // namespace

ReadResult parseHxn(std::string_view text) {
    Json json;
    try {
        json = Json::parse(text);
    } catch (const Json::parse_error& e) {
        const std::size_t end = std::min(e.byte > 0 ? e.byte - 1 : 0, text.size());
        const auto line = 1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(end), '\n');
        return {std::nullopt, "JSON non valido alla riga " + std::to_string(line)};
    }

    std::string error;
    Fields file(json, "file", error);
    // Format and version come first: other versions may have other fields.
    if (const Json* format = file.require("format"); format && *format != "hexaxon") {
        file.fail("non è un circuito Hexaxon (format diverso da \"hexaxon\")");
    }
    if (const Json* version = file.require("version"); version && *version != kVersion) {
        file.fail("versione sconosciuta: " + version->dump());
    }
    file.allowOnly({"format", "version", "neurons", "synapses"});
    const Json* neurons = file.requireArray("neurons");
    const Json* synapses = file.requireArray("synapses");
    if (!error.empty()) return {std::nullopt, error};

    Circuit circuit;
    circuit.neurons.reserve(neurons->size());
    circuit.synapses.reserve(synapses->size());
    for (const Json& item : *neurons) {
        circuit.neurons.push_back(readNeuron(item, circuit.neurons.size() + 1, error));
        if (!error.empty()) return {std::nullopt, error};
    }
    for (const Json& item : *synapses) {
        circuit.synapses.push_back(readSynapse(item, circuit.synapses.size() + 1, error));
        if (!error.empty()) return {std::nullopt, error};
    }
    if (auto invalid = findError(circuit)) return {std::nullopt, *invalid};
    return {std::move(circuit), {}};
}

ReadResult readHxn(const std::filesystem::path& path) {
    // Opening a directory succeeds on Linux; only reading it fails.
    std::error_code ignored;
    std::ifstream file(path, std::ios::binary);
    if (!file || std::filesystem::is_directory(path, ignored)) {
        return {std::nullopt, "impossibile leggere " + path.string()};
    }
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    return parseHxn(text);
}

std::string formatHxn(const Circuit& circuit) {
    return "{\n  \"format\": \"hexaxon\",\n  \"version\": " + std::to_string(kVersion) +
           ",\n  \"neurons\": " + formatRows(circuit.neurons, formatNeuron) +
           ",\n  \"synapses\": " + formatRows(circuit.synapses, formatSynapse) + "\n}\n";
}

std::optional<std::string> writeHxn(const std::filesystem::path& path, const Circuit& circuit) {
    // Write a new file and swap it in, so that a failure never damages the old one.
    const std::string message = "impossibile scrivere " + path.string();
    std::error_code error;
    const bool replaces = std::filesystem::exists(path, error);
    if (error || std::filesystem::is_directory(path, error)) return message;
    error.clear();  // is_directory also reports a missing file
    const auto target = replaces ? std::filesystem::canonical(path, error) : path;
    if (error) return message;
    auto temporary = target;
    temporary += ".tmp";

    std::ofstream file(temporary, std::ios::binary);
    file << formatHxn(circuit);
    file.close();
    if (file && replaces) {
        std::filesystem::permissions(temporary, std::filesystem::status(target, error).permissions(),
                                     error);
    }
    if (file && !error) std::filesystem::rename(temporary, target, error);
    if (!file || error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return message;
    }
    return std::nullopt;
}

}  // namespace hexaxon
