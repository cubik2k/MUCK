#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "resource/DataFileSystem.h"
#include "resource/FrmResolver.h"
#include "support/Fixtures.h"

using namespace geck;

namespace {

// A folder of loose files under the build tree, removed with everything in it at the end.
class DataFolder {
public:
    explicit DataFolder(const std::string& name)
        : _root(std::filesystem::path(GECK_TEST_TMP_DIR) / name) {
        std::filesystem::remove_all(_root);
        std::filesystem::create_directories(_root);
    }
    ~DataFolder() {
        std::error_code ec;
        std::filesystem::remove_all(_root, ec);
    }
    DataFolder(const DataFolder&) = delete;
    DataFolder& operator=(const DataFolder&) = delete;

    void write(const std::string& file, const std::string& text) const {
        std::filesystem::create_directories((_root / file).parent_path());
        std::ofstream(_root / file, std::ios::binary) << text;
    }
    const std::filesystem::path& root() const { return _root; }

private:
    std::filesystem::path _root;
};

std::optional<std::string> textOf(const resource::DataFileSystem& files, const std::string& path) {
    const auto bytes = files.readRawBytes(path);
    return bytes ? std::optional(std::string(bytes->begin(), bytes->end())) : std::nullopt;
}

std::vector<std::string> listOf(const resource::DataFileSystem& files, const std::string& pattern) {
    std::vector<std::string> names;
    for (const auto& path : files.list(pattern)) {
        names.push_back(path.generic_string());
    }
    return names;
}

} // namespace

TEST_CASE("a mod's file wins over the game's whatever the case of its name", "[data_files]") {
    const DataFolder game("data_files_game");
    game.write("scripts/scripts.lst", "game");
    game.write("maps/only_game.map", "game");
    const DataFolder mod("data_files_mod");
    mod.write("Scripts/Scripts.LST", "mod");
    mod.write("MAPS/Village.MAP", "mod");

    resource::DataFileSystem files;
    files.addDataPath(game.root());
    files.addDataPath(mod.root());

    for (const std::string path : { "scripts/scripts.lst", "/scripts/scripts.lst", "Scripts/Scripts.LST", "SCRIPTS/scripts.lst" }) {
        CAPTURE(path);
        CHECK(files.exists(path));
        CHECK(textOf(files, path) == "mod");
        const auto source = files.sourceInfo(path);
        REQUIRE(source);
        CHECK(source->sourcePath.filename() == "data_files_mod");
    }
    CHECK(textOf(files, "MAPS/ONLY_GAME.MAP") == "game");
    CHECK(textOf(files, "maps/village.map") == "mod");
    CHECK_FALSE(files.exists("maps/nowhere.map"));
    CHECK_FALSE(textOf(files, "maps/nowhere.map"));
}

TEST_CASE("the order of the data paths still decides", "[data_files]") {
    const DataFolder first("data_files_first");
    first.write("Text/a.txt", "first");
    const DataFolder second("data_files_second");
    second.write("text/a.txt", "second");

    resource::DataFileSystem files;
    files.addDataPath(second.root());
    files.addDataPath(first.root());
    // Spelled exactly as in the folder that comes earlier, and still the later one answers.
    CHECK(textOf(files, "text/a.txt") == "first");
}

TEST_CASE("a file is listed once, under the game's spelling, and found by its extension in any case", "[data_files]") {
    const DataFolder game("data_files_list_game");
    game.write("maps/village.map", "game");
    const DataFolder mod("data_files_list_mod");
    mod.write("MAPS/VILLAGE.MAP", "mod");
    mod.write("MAPS/NEW.MAP", "mod");

    resource::DataFileSystem files;
    files.addDataPath(game.root());
    files.addDataPath(mod.root());
    CHECK(listOf(files, "*.map") == std::vector<std::string>{ "/MAPS/NEW.MAP", "/maps/village.map" });
    CHECK(listOf(files, "*").size() == 2);
}

TEST_CASE("files written after mounting are found in any case once refreshed", "[data_files]") {
    const DataFolder mod("data_files_refresh");
    mod.write("a.txt", "a");
    resource::DataFileSystem files;
    files.addDataPath(mod.root());

    mod.write("Data/Maps.TXT", "new");
    CHECK_FALSE(files.exists("data/maps.txt"));
    files.refresh();
    CHECK(textOf(files, "data/maps.txt") == "new");
}

TEST_CASE("an art path has its type in any case", "[data_files]") {
    CHECK(resource::frmTypeForArtPath("/Art/Walls/FEN1000.FRM") == Frm::FRM_TYPE::WALL);
    CHECK(resource::frmTypeForArtPath("art/scenery/block.frm") == Frm::FRM_TYPE::SCENERY);
}

TEST_CASE("the game's copy of a file, whether a mod's replaces it, and where it lies", "[data_files]") {
    const DataFolder game("data_files_original_game");
    game.write("data/city.txt", "game");
    game.write("maps/desert1.map", "game");
    const DataFolder mod("data_files_original_mod");
    mod.write("data/City.txt", "mod");
    mod.write("maps/flagstaff.map", "mod");

    resource::DataFileSystem files;
    files.addDataPath(game.root());
    files.addDataPath(mod.root());

    CHECK(textOf(files, "data/city.txt") == "mod");
    const auto original = files.readOriginalRawBytes("data/city.txt");
    REQUIRE(original.has_value());
    CHECK(std::string(original->begin(), original->end()) == "game");

    CHECK(files.isFromLaterDataPath("data/city.txt"));
    CHECK(files.isFromLaterDataPath("maps/flagstaff.map"));
    CHECK_FALSE(files.isFromLaterDataPath("maps/desert1.map"));
    CHECK_FALSE(files.isFromLaterDataPath("maps/nowhere.map"));

    const auto onDisk = files.diskPath("data/city.txt");
    REQUIRE(onDisk.has_value());
    CHECK(std::filesystem::equivalent(*onDisk, mod.root() / "data/City.txt"));
    CHECK_FALSE(files.diskPath("maps/nowhere.map").has_value());
}

TEST_CASE("texts come from the language folder of fallout2.cfg, else from english", "[data_files]") {
    const DataFolder game("data_files_language");
    game.write("fallout2.cfg", "[sound]\nlanguage=german\n\n[system]\nexecutable=game\nlanguage = Polish\r\n");
    game.write("text/english/game/map.msg", "en");
    game.write("text/polish/game/map.msg", "pl");
    game.write("text/english/game/pro_item.msg", "only en");

    resource::DataFileSystem files;
    files.addDataPath(game.root());

    CHECK(files.language() == "polish");
    CHECK(textOf(files, "text/english/game/map.msg") == "pl");
    CHECK(textOf(files, "/Text/English/game/map.msg") == "pl");
    CHECK(textOf(files, "text/english/game/pro_item.msg") == "only en");
    CHECK(files.localizedPath("text/english/game/map.msg") == std::filesystem::path("text/polish/game/map.msg"));
    CHECK(files.localizedPath("text/english/game/pro_item.msg") == std::filesystem::path("text/english/game/pro_item.msg"));

    files.setLanguage("english");
    CHECK(textOf(files, "text/english/game/map.msg") == "en");
}
