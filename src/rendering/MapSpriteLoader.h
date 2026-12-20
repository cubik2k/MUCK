#pragma once

#include <SFML/Graphics.hpp>

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace geck {

class HexagonGrid;
class Map;
class Object;
struct MapObject;
class Tile;

namespace resource {
    class GameResources;
}

class MapSpriteLoader {
public:
    struct LoadingErrors {
        size_t objectsSkipped = 0;
        std::set<std::string> failedFrmNames;
        std::vector<std::pair<std::string, int>> failedObjects;

        void clear();
        bool hasErrors() const;
    };

    MapSpriteLoader(resource::GameResources& resources, const HexagonGrid& hexgrid);

    void loadSprites(
        Map& map,
        int elevation,
        std::vector<sf::Sprite>& floorSprites,
        std::vector<sf::Sprite>& roofSprites,
        std::vector<std::shared_ptr<Object>>& objects,
        std::vector<sf::Sprite>& wallBlockerOverlays);
    void loadTileSprites(Map& map, int elevation, std::vector<sf::Sprite>& floorSprites, std::vector<sf::Sprite>& roofSprites) const;
    void loadObjectSprites(Map& map, int elevation, std::vector<std::shared_ptr<Object>>& objects, std::vector<sf::Sprite>& wallBlockerOverlays);
    void appendObjectSprite(
        const std::shared_ptr<MapObject>& mapObject,
        const std::shared_ptr<Object>& object,
        std::vector<std::shared_ptr<Object>>& objects,
        std::vector<sf::Sprite>& wallBlockerOverlays) const;
    void updateTileSprite(
        int hexIndex,
        bool isRoof,
        int elevation,
        const std::vector<Tile>& elevationTiles,
        std::vector<sf::Sprite>& floorSprites,
        std::vector<sf::Sprite>& roofSprites) const;

    const LoadingErrors& lastLoadErrors() const { return _lastLoadErrors; }

    /// Whether a light source whose own art draws nothing (the Light Source scenery) shows as the editor's light
    /// marker, so it can be seen and clicked. Off by default: rendered pictures of a map stay as the game draws it.
    void setShowLightMarkers(bool show) { _showLightMarkers = show; }

private:
    void createWallBlockerOverlay(const std::shared_ptr<MapObject>& mapObject, int hexPosition, std::vector<sf::Sprite>& wallBlockerOverlays) const;
    void markInvisibleLight(Object& object) const;
    static const sf::Texture& blankTexture();

    resource::GameResources& _resources;
    const HexagonGrid& _hexgrid;
    LoadingErrors _lastLoadErrors;
    bool _showLightMarkers = false;
};

} // namespace geck
