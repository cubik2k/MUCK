#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#include "editor/HexagonGrid.h"
#include "editor/Object.h"
#include "format/frm/Direction.h"
#include "format/frm/Frame.h"
#include "format/frm/Frm.h"
#include "format/map/MapObject.h"
#include "rendering/MapSpriteLoader.h"
#include "resource/GameResources.h"
#include "util/Constants.h"

using namespace geck;

namespace {

constexpr int HEX = 19280;
constexpr uint16_t MARKER_WIDTH = 8;
constexpr uint16_t MARKER_HEIGHT = 4;

void putBE16(std::vector<char>& bytes, uint16_t value) {
    bytes.push_back(static_cast<char>(value >> 8));
    bytes.push_back(static_cast<char>(value & 0xFF));
}

void putBE32(std::vector<char>& bytes, uint32_t value) {
    putBE16(bytes, static_cast<uint16_t>(value >> 16));
    putBE16(bytes, static_cast<uint16_t>(value & 0xFFFF));
}

/// An 8x4 light.frm of one visible colour.
std::vector<char> markerFrm() {
    std::vector<char> bytes;
    putBE32(bytes, 4);  // version
    putBE16(bytes, 10); // fps
    putBE16(bytes, 0);  // action frame
    putBE16(bytes, 1);  // frames per direction
    for (int i = 0; i < 6 * 2; ++i) {
        putBE16(bytes, 0); // shifts
    }
    for (int i = 0; i < 6; ++i) {
        putBE32(bytes, 0); // direction offsets
    }
    putBE32(bytes, 12 + MARKER_WIDTH * MARKER_HEIGHT);
    putBE16(bytes, MARKER_WIDTH);
    putBE16(bytes, MARKER_HEIGHT);
    putBE32(bytes, MARKER_WIDTH * MARKER_HEIGHT);
    putBE16(bytes, 0);
    putBE16(bytes, 0);
    bytes.insert(bytes.end(), MARKER_WIDTH * MARKER_HEIGHT, static_cast<char>(5));
    return bytes;
}

void writeFile(const std::filesystem::path& path, const std::vector<char>& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

/// A throwaway data folder with a palette and the editor's light marker.
struct LightData {
    std::filesystem::path root;

    LightData()
        : root(std::filesystem::temp_directory_path() / "geck_light_markers") { // NOSONAR: throwaway test dir
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "art" / "misc");
        writeFile(root / "art" / "misc" / "light.frm", markerFrm());
        writeFile(root / "color.pal", std::vector<char>(0x8300, 0));
    }

    LightData(const LightData&) = delete;
    LightData& operator=(const LightData&) = delete;

    ~LightData() {
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
    }
};

/// Art of one transparent pixel, as art/scenery/block.frm is, or of one visible pixel.
Frm onePixelFrm(uint8_t colour) {
    Frm frm{ "test.frm" };
    Frame frame{ 1, 1 };
    frame.data()[0] = colour;
    Direction direction;
    direction.setFrames({ frame });
    frm.setDirections({ direction });
    return frm;
}

struct Placed {
    std::shared_ptr<MapObject> mapObject = std::make_shared<MapObject>();
    std::shared_ptr<Object> object;

    Placed(const HexagonGrid& grid, const Frm& frm, uint32_t pid, uint32_t radius, uint32_t intensity) {
        mapObject->pro_pid = pid;
        mapObject->light_radius = radius;
        mapObject->light_intensity = intensity;
        object = std::make_shared<Object>(&frm);
        object->setMapObject(mapObject);
        object->setHexPosition(grid.getHexByPosition(HEX)->get());
        mapObject->direction = 3; // the art has one direction only: the marker must not reset this
    }
};

constexpr uint32_t OTHER_SCENERY = 0x02000000 | 7;

} // namespace

TEST_CASE("A light whose art draws nothing shows the light marker on its hex", "[light_markers]") {
    LightData data;
    resource::GameResources resources;
    resources.files().addDataPath(data.root);
    HexagonGrid grid;
    const Hex& hex = grid.getHexByPosition(HEX)->get();
    const Frm invisible = onePixelFrm(0);
    const Frm visible = onePixelFrm(5);

    MapSpriteLoader loader(resources, grid);
    loader.setShowLightMarkers(true);
    std::vector<std::shared_ptr<Object>> objects;
    std::vector<sf::Sprite> overlays;

    SECTION("an invisible light is drawn, and its map data is left alone") {
        Placed light(grid, invisible, OTHER_SCENERY, 4, 0x8000);
        loader.appendObjectSprite(light.mapObject, light.object, objects, overlays);

        REQUIRE(light.object->hasStandInArt());
        const auto bounds = light.object->getSprite().getGlobalBounds();
        CHECK(bounds.size.x == static_cast<float>(MARKER_WIDTH));
        CHECK(bounds.size.y == static_cast<float>(MARKER_HEIGHT));
        CHECK(bounds.position.x == static_cast<float>(hex.x() - MARKER_WIDTH / 2));
        CHECK(bounds.position.y == static_cast<float>(hex.y() - MARKER_HEIGHT / 2));
        CHECK(light.mapObject->direction == 3);
        CHECK(light.mapObject->position == HEX);
        CHECK(light.object->getFrm() == &invisible);
    }

    SECTION("the marker follows the light to another hex") {
        Placed light(grid, invisible, OTHER_SCENERY, 4, 0x8000);
        loader.appendObjectSprite(light.mapObject, light.object, objects, overlays);
        const Hex& other = grid.getHexByPosition(12345)->get();
        light.object->setHexPosition(other);
        light.object->rotate();

        const auto bounds = light.object->getSprite().getGlobalBounds();
        CHECK(bounds.size.x == static_cast<float>(MARKER_WIDTH));
        CHECK(bounds.position.x == static_cast<float>(other.x() - MARKER_WIDTH / 2));
        CHECK(bounds.position.y == static_cast<float>(other.y() - MARKER_HEIGHT / 2));
    }

    SECTION("a Light Source just placed has no light yet but is drawn too") {
        Placed light(grid, invisible, LightSources::LIGHT_SOURCE_PID, 0, 0);
        loader.appendObjectSprite(light.mapObject, light.object, objects, overlays);
        CHECK(light.object->hasStandInArt());
    }

    SECTION("a lamp with art of its own keeps it") {
        Placed lamp(grid, visible, OTHER_SCENERY, 4, 0x8000);
        loader.appendObjectSprite(lamp.mapObject, lamp.object, objects, overlays);
        CHECK_FALSE(lamp.object->hasStandInArt());
    }

    SECTION("an invisible piece that gives no light stays invisible") {
        Placed blocker(grid, invisible, WallBlockers::SECRET_BLOCKING_HEX_PID, 0, 0);
        loader.appendObjectSprite(blocker.mapObject, blocker.object, objects, overlays);
        CHECK_FALSE(blocker.object->hasStandInArt());
    }

    SECTION("pictures of a map are drawn without markers") {
        MapSpriteLoader plain(resources, grid);
        Placed light(grid, invisible, LightSources::LIGHT_SOURCE_PID, 4, 0x8000);
        plain.appendObjectSprite(light.mapObject, light.object, objects, overlays);
        CHECK_FALSE(light.object->hasStandInArt());
    }
}
