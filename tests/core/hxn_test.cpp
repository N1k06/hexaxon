#include "core/hxn.h"

#include <doctest/doctest.h>

#include "files.h"
#include "temporary_folder.h"

using namespace hexaxon;

namespace {

std::string file(const std::string& neurons, const std::string& synapses = "") {
    return R"({"format": "hexaxon", "version": 1, "neurons": [)" + neurons + R"(], "synapses": [)" +
           synapses + "]}";
}

std::string errorOf(const std::string& text) {
    const ReadResult result = parseHxn(text);
    CHECK(result.circuit.has_value() == result.error.empty());
    return result.error;
}

}  // namespace

TEST_CASE("generated files survive a round trip byte by byte") {
    auto paths = test::filesIn("examples", ".hxn");
    const auto random = test::filesIn("tests/golden", ".hxn");
    paths.insert(paths.end(), random.begin(), random.end());
    REQUIRE(paths.size() >= 15);
    for (const auto& path : paths) {
        CAPTURE(path.string());
        const ReadResult result = readHxn(path);
        REQUIRE_MESSAGE(result.circuit, result.error);
        CHECK(formatHxn(*result.circuit) == test::readText(path));
    }
}

TEST_CASE("omitted fields take the default") {
    const ReadResult result =
        parseHxn(file(R"({"id": 3, "q": -1, "r": 2})", R"({"from": 3, "to": 3})"));
    REQUIRE_MESSAGE(result.circuit, result.error);
    Circuit expected;
    expected.neurons = {{.id = 3, .position = {-1, 2}}};
    expected.synapses = {{.from = 3, .to = 3, .weight = 1, .delay = 1}};
    CHECK(*result.circuit == expected);
}

TEST_CASE("labels with special characters and empty circuits survive") {
    Circuit circuit;
    CHECK(parseHxn(formatHxn(circuit)).circuit == circuit);
    circuit.neurons = {{.id = 1, .label = "è \"x\" \\ \n → 🙂"}};
    CHECK(parseHxn(formatHxn(circuit)).circuit == circuit);
}

TEST_CASE("the error names the wrong element") {
    CHECK(errorOf("{\n\"format\": \"hexaxon\",\n oops") == "JSON non valido alla riga 3");
    CHECK(errorOf("") == "JSON non valido alla riga 1");
    CHECK(errorOf("[]") == "file: deve essere un oggetto");
    CHECK(errorOf("{}") == "file: manca il campo format");
    CHECK(errorOf(R"({"format": "x"})") ==
          "file: non è un circuito Hexaxon (format diverso da \"hexaxon\")");
    CHECK(errorOf(R"({"format": "hexaxon", "version": 2, "modules": []})") ==
          "file: versione sconosciuta: 2");
    CHECK(errorOf(R"({"format": "hexaxon", "version": 1, "neurons": []})") ==
          "file: manca il campo synapses");
    CHECK(errorOf(R"({"format": "hexaxon", "version": 1, "neurons": {}, "synapses": []})") ==
          "file: neurons deve essere una lista");

    const std::string good = R"({"id": 1, "q": 0, "r": 0}, )";
    CHECK(errorOf(file(good + "5")) == "neurone n. 2 del file: deve essere un oggetto");
    CHECK(errorOf(file(good + R"({"id": 2, "q": 0})")) ==
          "neurone n. 2 del file: manca il campo r");
    CHECK(errorOf(file(good + R"({"id": 2, "q": 1, "r": 0, "treshold": 3})")) ==
          "neurone n. 2 del file: campo sconosciuto \"treshold\"");
    CHECK(errorOf(file(R"({"id": 1, "q": 0.5, "r": 0})")) ==
          "neurone n. 1 del file: q deve essere un numero intero");
    CHECK(errorOf(file(R"({"id": 2147483648, "q": 0, "r": 0})")) ==
          "neurone n. 1 del file: id 2147483648 fuori intervallo");
    CHECK(errorOf(file(R"({"id": 1, "q": -2147483649, "r": 0})")) ==
          "neurone n. 1 del file: q -2147483649 fuori intervallo");
    CHECK(errorOf(file(R"({"id": 1, "q": 0, "r": 0, "label": 5})")) ==
          "neurone n. 1 del file: label deve essere un testo");
    CHECK(errorOf(file(R"({"id": 1, "q": 0, "r": 0, "stimulus": [0, "1"]})")) ==
          "neurone n. 1 del file: stimulus deve essere un numero intero");
    CHECK(errorOf(file(R"({"id": 1, "q": 0, "r": 0})", R"({"from": 1})")) ==
          "sinapsi n. 1 del file: manca il campo to");
    CHECK(errorOf(file(R"({"id": 1, "q": 0, "r": 0})", R"({"from": 1, "to": 4})")) ==
          "sinapsi 1 → 4: il neurone 4 non esiste");
}

TEST_CASE("files are written and read back; unreadable paths are errors") {
    const test::TemporaryFolder folder;
    const auto path = folder.path / "a.hxn";
    Circuit circuit;
    circuit.neurons = {{.id = 1, .label = "a"}};
    CHECK_FALSE(writeHxn(path, circuit));
    CHECK(readHxn(path).circuit == circuit);
    std::filesystem::remove(path);
    CHECK(readHxn(path).error == "impossibile leggere " + path.string());
    CHECK_FALSE(readHxn(test::kRoot).circuit);
    CHECK(writeHxn(path / "missing" / "x.hxn", circuit));
}

TEST_CASE("saving replaces the target of a link, keeps permissions and leaves no other file") {
    namespace fs = std::filesystem;
    const test::TemporaryFolder temporary;
    const fs::path& folder = temporary.path;
    Circuit circuit;
    REQUIRE_FALSE(writeHxn(folder / "a.hxn", circuit));
    fs::permissions(folder / "a.hxn", fs::perms::owner_read | fs::perms::owner_write);
    fs::create_symlink(folder / "a.hxn", folder / "link.hxn");
    circuit.neurons = {{.id = 1}};
    CHECK_FALSE(writeHxn(folder / "link.hxn", circuit));
    CHECK(fs::is_symlink(folder / "link.hxn"));
    CHECK(readHxn(folder / "a.hxn").circuit == circuit);
    CHECK(fs::status(folder / "a.hxn").permissions() ==
          (fs::perms::owner_read | fs::perms::owner_write));
    CHECK(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 2);
    CHECK(writeHxn(folder, circuit));
}
