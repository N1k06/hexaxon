#include "app/window_title.h"

#include <doctest/doctest.h>

TEST_CASE("the window title is the application name") {
    CHECK(hexaxon::windowTitle() == "Hexaxon");
}
