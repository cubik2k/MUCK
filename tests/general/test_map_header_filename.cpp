#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>

#include "format/map/Map.h"
#include "reader/map/MapReader.h"
#include "writer/map/MapWriter.h"
#include "support/ProStubProvider.h"
#include "support/TempFile.h"

using namespace geck;
using namespace geck::test;

namespace {

// The header field comes back NUL-padded to FILENAME_LENGTH; compare the name itself.
std::string headerName(const std::string& field) {
    return field.substr(0, field.find('\0'));
}

} // namespace

TEST_CASE("headerFilenameFor upper-cases the file name, as the original mapper stores it", "[map][header]") {
    CHECK(MapWriter::headerFilenameFor("D:/game/data/maps/nuketmpl.map") == "NUKETMPL.MAP");
    CHECK(MapWriter::headerFilenameFor("ArTemple.MAP") == "ARTEMPLE.MAP");
    // 15 characters still fit beside the terminating NUL; 16 do not.
    CHECK(MapWriter::headerFilenameFor("abcdefghijk.map") == "ABCDEFGHIJK.MAP");
    CHECK(MapWriter::headerFilenameFor("abcdefghijkl.map").empty());
    CHECK(MapWriter::headerFilenameFor("").empty());
}

// A map copied from another one keeps that map's name in its header, and fallout2-ce finds a
// loaded map in maps.txt by that name: the copy has to carry the name of the file it is saved to.
TEST_CASE("MapWriter writes the given header name instead of the map's own", "[map][header]") {
    StubProvider provider;
    auto map = Map::createEmptyMapFile();
    map.header.filename = "MBCLOSE.MAP";

    TempFile file{ "geck_map_header_filename", ".map" };
    {
        MapWriter writer{ [&](int32_t pid) { return provider.load(static_cast<uint32_t>(pid)); } };
        writer.openFile(file.path());
        writer.setHeaderFilename(MapWriter::headerFilenameFor("nuketmpl.map"));
        REQUIRE(writer.write(map));
    }

    MapReader reader{ [&](uint32_t pid) { return provider.load(pid); } };
    auto reloaded = reader.openFile(file.path());
    REQUIRE(reloaded != nullptr);
    CHECK(headerName(reloaded->getMapFile().header.filename) == "NUKETMPL.MAP");
}

TEST_CASE("MapWriter keeps the map's own header name when none is given", "[map][header]") {
    StubProvider provider;
    auto map = Map::createEmptyMapFile();
    map.header.filename = "ARTEMPLE.MAP";

    TempFile file{ "geck_map_header_filename_kept", ".map" };
    {
        MapWriter writer{ [&](int32_t pid) { return provider.load(static_cast<uint32_t>(pid)); } };
        writer.openFile(file.path());
        REQUIRE(writer.write(map));
    }

    MapReader reader{ [&](uint32_t pid) { return provider.load(pid); } };
    auto reloaded = reader.openFile(file.path());
    REQUIRE(reloaded != nullptr);
    CHECK(headerName(reloaded->getMapFile().header.filename) == "ARTEMPLE.MAP");
}
