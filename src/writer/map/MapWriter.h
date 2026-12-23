#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>

#include "writer/FileWriter.h"
#include "format/map/Map.h"
#include "format/map/MapScript.h"
#include "format/map/MapObject.h"

namespace geck {

class Pro;

class MapWriter : public FileWriter<Map::MapFile> {
public:
    MapWriter(std::function<Pro*(int32_t PID)> loadProCallback)
        : _loadProCallback(loadProCallback) { }
    virtual ~MapWriter() = default;

    bool write(const Map::MapFile& map) override;

    /// The name the header's 16-byte filename field needs for a map stored at @p path: the file
    /// name upper-cased, as the original mapper writes it ("ARTEMPLE.MAP"). Empty when it does not
    /// fit the field (15 characters and the terminating NUL).
    [[nodiscard]] static std::string headerFilenameFor(const std::filesystem::path& path);

    /// Writes @p name into the header instead of the map's own header.filename. fallout2-ce finds a
    /// loaded map in maps.txt by this name (mapLoad: wmMapMatchNameToIdx), so a map saved under a
    /// new name has to carry it, or the game takes it for the map it was copied from. Empty keeps
    /// the map's own name.
    void setHeaderFilename(std::string name) { _headerFilename = std::move(name); }

private:
    void writeScript(const MapScript& script);
    void writeObject(const MapObject& object);

    std::function<Pro*(int32_t PID)> _loadProCallback;
    uint32_t _mapVersion = 20; // the version being written: 19 writes Fallout 1 ladders
    std::string _headerFilename; ///< see setHeaderFilename(); empty keeps header.filename
};

} // namespace geck
