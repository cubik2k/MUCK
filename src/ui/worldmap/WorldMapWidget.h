#pragma once

#include <QWidget>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QListWidget;
class QStackedWidget;
class QToolButton;

namespace geck::resource {
class GameResources;
}

namespace geck::worldmap {
class WorldMapScene;
struct AreaMarker;
}

namespace geck {

class WorldMapView;

/// The World Map screen: the rendered worldmap next to a searchable list of its areas.
///
/// Sits in the main window's central stack alongside the welcome screen and the map editor, because
/// it is a view of the game's data rather than of any one map — it needs mounted game data but no
/// open map.
class WorldMapWidget : public QWidget {
    Q_OBJECT

public:
    explicit WorldMapWidget(resource::GameResources& resources, QWidget* parent = nullptr);
    ~WorldMapWidget() override;

    /// (Re)reads city.txt/worldmap.txt and redraws. Safe to call whenever the data paths change;
    /// returns false (and shows why, in place of the map) when there is no worldmap to draw.
    bool reload();

    /// True once a worldmap has been loaded successfully.
    [[nodiscard]] bool hasScene() const;

    /// Where a city.txt read from a .dat is saved: the writable data folder, or nullopt.
    void setWritableRoot(std::function<std::optional<std::filesystem::path>()> writableRoot);
    /// Areas moved and not saved yet.
    [[nodiscard]] bool hasUnsavedChanges() const;
    /// Asks whether to save the moved areas first. False when the user cancels.
    bool confirmDiscard();

Q_SIGNALS:
    /// The user asked to open a map belonging to an area (double-click, or the Open Map button).
    void openMapRequested(const QString& mapFileName);

private:
    void setupUi();
    void refreshAreaList();
    /// Puts the scene's missingArt() on screen, so black tiles and unclickable markers have a
    /// visible cause rather than only a log line.
    void showMissingArt();
    void onAreaSelected(const worldmap::AreaMarker* area);
    void onAreaActivated(const worldmap::AreaMarker* area);
    void onHovered(int worldX, int worldY, const worldmap::AreaMarker* area);
    void onFilterChanged(const QString& text);
    /// Whether an area passes the shown-at-start and mod filters (the text filter is the list's alone).
    [[nodiscard]] bool passesAreaFilter(const worldmap::AreaMarker& area) const;
    void applyAreaFilter();
    void showPosition(const worldmap::AreaMarker* area);
    void onPositionEdited();
    void onSizeEdited();
    void updateChangesState();
    bool saveCity();

    resource::GameResources& _resources;

    QStackedWidget* _canvasStack = nullptr; ///< the map, or the placeholder in its place
    WorldMapView* _view = nullptr;
    QLabel* _status = nullptr;      ///< live pointer readout: position, terrain, area
    QLabel* _summary = nullptr;     ///< what was loaded; not overwritten by the readout
    QLabel* _warning = nullptr;     ///< missing art, hidden when there is none
    QLabel* _placeholder = nullptr; ///< shown instead of the map when there is no worldmap data
    QLineEdit* _filter = nullptr;
    QListWidget* _areaList = nullptr;
    QToolButton* _openMapButton = nullptr;
    QComboBox* _shownFilter = nullptr; ///< all / known at start / hidden at start
    QCheckBox* _modOnly = nullptr;
    QSpinBox* _posX = nullptr;
    QSpinBox* _posY = nullptr;
    QComboBox* _sizeBox = nullptr; ///< small / medium / large, in CityAreaSize order
    QCheckBox* _dragAreas = nullptr;
    QToolButton* _saveButton = nullptr;
    QToolButton* _revertButton = nullptr;
    QLabel* _changes = nullptr;
    int _selectedIndex = -1; ///< city.txt index of the selected area, -1 when none
    std::function<std::optional<std::filesystem::path>()> _writableRoot;

    std::shared_ptr<worldmap::WorldMapScene> _scene;
    std::string _selectedMapFile; ///< the first map of the selected area, "" when none
};

} // namespace geck
