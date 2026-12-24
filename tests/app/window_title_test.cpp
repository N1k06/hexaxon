#include "app/window_title.h"

#include <doctest/doctest.h>

using hexaxon::windowTitle;

TEST_CASE("the window title shows the file and whether it is modified") {
    CHECK(windowTitle("", false) == "Hexaxon");
    CHECK(windowTitle("", true) == "senza nome • — Hexaxon");
    CHECK(windowTitle("ring.hxn", false) == "ring.hxn — Hexaxon");
    CHECK(windowTitle("ring.hxn", true) == "ring.hxn • — Hexaxon");
}
