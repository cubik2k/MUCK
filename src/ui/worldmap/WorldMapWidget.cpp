#include "ui/worldmap/WorldMapWidget.h"

#include "editor/worldmap/WorldMapScene.h"
#include "ui/theme/ThemeManager.h"
#include "ui/worldmap/WorldMapView.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSplitter>
#include <QStackedWidget>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

#include "resource/GameResources.h"

#include <spdlog/spdlog.h>

#include <fstream>
#include <system_error>

namespace geck {

namespace {

    // Wide enough for the longest shipped area name plus its "known at start" marker.
    constexpr int AREA_LIST_WIDTH = 220;

    constexpr int AREA_INDEX_ROLE = Qt::UserRole;

    // The choices of the shown-at-start filter, in the combo box's order.
    enum class StartFilter {
        All = 0,
        Known = 1,
        Hidden = 2,
    };

    // world_pos is a screen position in the engine's 640x480 interface; this leaves room past the
    // edges of the biggest worldmaps without letting a typo throw an area into the thousands.
    constexpr int MAX_WORLD_POS = 4000;

} // namespace

WorldMapWidget::WorldMapWidget(resource::GameResources& resources, QWidget* parent)
    : QWidget(parent)
    , _resources(resources) {
    setupUi();
}

WorldMapWidget::~WorldMapWidget() = default;

bool WorldMapWidget::hasScene() const {
    return _scene != nullptr;
}

void WorldMapWidget::setupUi() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(ui::theme::spacing::MARGIN_NORMAL, ui::theme::spacing::MARGIN_NORMAL,
        ui::theme::spacing::MARGIN_NORMAL, ui::theme::spacing::MARGIN_NORMAL);
    layout->setSpacing(ui::theme::spacing::NORMAL);

    auto* toolbar = new QHBoxLayout();
    toolbar->setSpacing(ui::theme::spacing::NORMAL);

    auto* markers = new QCheckBox(tr("Markers"), this);
    markers->setChecked(true);
    markers->setToolTip(tr("Draw the area circles the game blends over the map"));
    connect(markers, &QCheckBox::toggled, this, [this](bool on) { _view->setMarkersVisible(on); });
    toolbar->addWidget(markers);

    auto* labels = new QCheckBox(tr("Labels"), this);
    labels->setChecked(true);
    labels->setToolTip(tr("Draw the area names under their circles"));
    connect(labels, &QCheckBox::toggled, this, [this](bool on) { _view->setLabelsVisible(on); });
    toolbar->addWidget(labels);

    _shownFilter = new QComboBox(this);
    _shownFilter->addItem(tr("All areas"));
    _shownFilter->addItem(tr("Known at start"));
    _shownFilter->addItem(tr("Hidden at start"));
    _shownFilter->setToolTip(tr("Show the areas the player knows from the start (start_state=On), the ones to be found, or all"));
    connect(_shownFilter, &QComboBox::currentIndexChanged, this, [this](int) { applyAreaFilter(); });
    toolbar->addWidget(_shownFilter);

    _modOnly = new QCheckBox(tr("Only the mod's"), this);
    _modOnly->setToolTip(tr("Only areas that are new or changed in the mod's city.txt, or that lead to a map of the mod"));
    connect(_modOnly, &QCheckBox::toggled, this, [this](bool) { applyAreaFilter(); });
    toolbar->addWidget(_modOnly);

    auto* fit = new QToolButton(this);
    fit->setText(tr("Fit"));
    fit->setToolTip(tr("Scale the whole world map to the window"));
    connect(fit, &QToolButton::clicked, this, [this] { _view->zoomToFit(); });
    toolbar->addWidget(fit);

    auto* actual = new QToolButton(this);
    actual->setText(tr("1:1"));
    actual->setToolTip(tr("Show the map at its native size, as the game draws it"));
    connect(actual, &QToolButton::clicked, this, [this] { _view->zoomToActualSize(); });
    toolbar->addWidget(actual);

    // Missing art is the scene's own diagnosis; without it on screen the user just sees black
    // tiles, or markers that cannot be clicked, with nothing to explain why.
    _warning = new QLabel(this);
    _warning->setStyleSheet(ui::theme::styles::statusWarning());
    _warning->setVisible(false);
    toolbar->addWidget(_warning);

    toolbar->addStretch();

    // Two labels, not one: the summary is about the map and the readout about the pointer, and a
    // single label meant the area count vanished on the first mouse move.
    _summary = new QLabel(this);
    _summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    toolbar->addWidget(_summary);

    _status = new QLabel(this);
    _status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    _status->setMinimumWidth(AREA_LIST_WIDTH);
    _status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    toolbar->addWidget(_status);
    layout->addLayout(toolbar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // Left: the map (or, when there is no worldmap data, an explanation in its place).
    _canvasStack = new QStackedWidget(splitter);
    _view = new WorldMapView(_canvasStack);
    _canvasStack->addWidget(_view);

    _placeholder = new QLabel(_canvasStack);
    _placeholder->setAlignment(Qt::AlignCenter);
    _placeholder->setWordWrap(true);
    _placeholder->setStyleSheet(ui::theme::styles::statusError());
    _canvasStack->addWidget(_placeholder);
    splitter->addWidget(_canvasStack);

    connect(_view, &WorldMapView::areaSelected, this, &WorldMapWidget::onAreaSelected);
    connect(_view, &WorldMapView::areaActivated, this, &WorldMapWidget::onAreaActivated);
    connect(_view, &WorldMapView::hovered, this, &WorldMapWidget::onHovered);
    connect(_view, &WorldMapView::areaMoved, this, [this](const worldmap::AreaMarker* area) {
        showPosition(area);
        updateChangesState();
    });

    // Right: the area list, filtered.
    auto* side = new QWidget(splitter);
    auto* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(ui::theme::spacing::TIGHT);

    _filter = new QLineEdit(side);
    _filter->setPlaceholderText(tr("Filter areas..."));
    _filter->setClearButtonEnabled(true);
    connect(_filter, &QLineEdit::textChanged, this, &WorldMapWidget::onFilterChanged);
    sideLayout->addWidget(_filter);

    _areaList = new QListWidget(side);
    _areaList->setMinimumWidth(AREA_LIST_WIDTH);
    connect(_areaList, &QListWidget::currentItemChanged, this, [this](const QListWidgetItem* item, QListWidgetItem*) {
        if (item != nullptr) {
            _view->revealArea(item->data(AREA_INDEX_ROLE).toInt());
        }
    });
    sideLayout->addWidget(_areaList, 1);

    _openMapButton = new QToolButton(side);
    _openMapButton->setText(tr("Open Map"));
    _openMapButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    _openMapButton->setEnabled(false);
    _openMapButton->setToolTip(tr("Open the selected area's first map in the editor"));
    connect(_openMapButton, &QToolButton::clicked, this, [this] {
        if (!_selectedMapFile.empty()) {
            Q_EMIT openMapRequested(QString::fromStdString(_selectedMapFile));
        }
    });
    sideLayout->addWidget(_openMapButton);

    // The selected area's place on the world map and its circle, as city.txt's world_pos and size give them.
    auto* position = new QGroupBox(tr("Position and size"), side);
    auto* positionLayout = new QFormLayout(position);
    _posX = new QSpinBox(position);
    _posY = new QSpinBox(position);
    for (QSpinBox* spin : { _posX, _posY }) {
        spin->setRange(0, MAX_WORLD_POS);
        spin->setKeyboardTracking(false); // typing 123 moves the area once, not to 1, 12 and 123
        spin->setEnabled(false);
        connect(spin, &QSpinBox::valueChanged, this, [this](int) { onPositionEdited(); });
    }
    positionLayout->addRow(tr("X:"), _posX);
    positionLayout->addRow(tr("Y:"), _posY);

    // In the enum's order, so the row is the CityAreaSize ordinal.
    _sizeBox = new QComboBox(position);
    _sizeBox->addItem(tr("Small"));
    _sizeBox->addItem(tr("Medium"));
    _sizeBox->addItem(tr("Large"));
    _sizeBox->setToolTip(tr("The circle the game draws for the area (city.txt size). It grows from its top-left corner, which world_pos sets."));
    _sizeBox->setEnabled(false);
    connect(_sizeBox, &QComboBox::currentIndexChanged, this, [this](int) { onSizeEdited(); });
    positionLayout->addRow(tr("Size:"), _sizeBox);

    _dragAreas = new QCheckBox(tr("Move areas with the mouse"), position);
    _dragAreas->setToolTip(tr("Drag an area's circle to move it; dragging empty terrain still moves the map"));
    connect(_dragAreas, &QCheckBox::toggled, this, [this](bool on) { _view->setAreaDragEnabled(on); });
    positionLayout->addRow(_dragAreas);

    auto* buttons = new QHBoxLayout();
    _saveButton = new QToolButton(position);
    _saveButton->setText(tr("Save city.txt"));
    _saveButton->setToolTip(tr("Write the moved and resized areas into city.txt. A new game starts with them; a saved game keeps the places it was saved with."));
    connect(_saveButton, &QToolButton::clicked, this, [this] { saveCity(); });
    buttons->addWidget(_saveButton);
    _revertButton = new QToolButton(position);
    _revertButton->setText(tr("Revert"));
    _revertButton->setToolTip(tr("Put the changed areas back the way city.txt has them"));
    connect(_revertButton, &QToolButton::clicked, this, [this] { reload(); });
    buttons->addWidget(_revertButton);
    buttons->addStretch();
    positionLayout->addRow(buttons);

    _changes = new QLabel(position);
    _changes->setWordWrap(true);
    positionLayout->addRow(_changes);
    sideLayout->addWidget(position);

    splitter->addWidget(side);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    layout->addWidget(splitter, 1);

    // The stack starts on the placeholder until a load succeeds.
    _canvasStack->setCurrentWidget(_placeholder);
    _placeholder->setText(tr("No world map loaded."));
}

bool WorldMapWidget::reload() {
    _scene = worldmap::WorldMapScene::load(_resources);
    _view->setScene(_scene);
    _selectedMapFile.clear();
    _openMapButton->setEnabled(false);
    _status->clear();
    _warning->setVisible(false);

    if (!_scene) {
        _placeholder->setText(tr("The world map needs city.txt, worldmap.txt and color.pal from the "
                                 "game data. Add a Fallout 2 data folder or master.dat in "
                                 "Preferences, then try again."));
        _canvasStack->setCurrentWidget(_placeholder);
        _areaList->clear();
        _summary->clear();
        return false;
    }

    _canvasStack->setCurrentWidget(_view);
    _selectedIndex = -1;
    showPosition(nullptr);
    applyAreaFilter();
    showMissingArt();
    _changes->clear();
    updateChangesState();
    return true;
}

void WorldMapWidget::showMissingArt() {
    const std::vector<std::string>& missing = _scene->missingArt();
    if (missing.empty()) {
        return;
    }

    spdlog::warn("World map: {} piece(s) of art are missing", missing.size());

    QStringList details;
    for (const std::string& entry : missing) {
        details << QString::fromStdString(entry);
    }
    _warning->setText(tr("%n art file(s) missing", "", static_cast<int>(missing.size())));
    _warning->setToolTip(details.join(QLatin1Char('\n')));
    _warning->setVisible(true);
}

void WorldMapWidget::refreshAreaList() {
    // Filling the list must not move the map: QListWidget makes the first inserted row current, and
    // that would fire currentItemChanged and scroll the view to an area the user never picked.
    const QSignalBlocker blocker(_areaList);

    _areaList->clear();
    if (!_scene) {
        return;
    }

    const QString filter = _filter->text().trimmed();
    for (const worldmap::AreaMarker& area : _scene->areas()) {
        const QString label = QString::fromStdString(area.label());
        const QString internal = QString::fromStdString(area.name);
        if (!passesAreaFilter(area)) {
            continue;
        }
        if (!filter.isEmpty()
            && !label.contains(filter, Qt::CaseInsensitive)
            && !internal.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }

        auto* item = new QListWidgetItem(label, _areaList);
        item->setData(AREA_INDEX_ROLE, area.index);
        item->setToolTip(internal);
        if (!area.knownAtStart) {
            // Areas the player has to find are dimmed, so the starting world reads at a glance.
            item->setForeground(QColor(ui::theme::colors::TEXT_SECONDARY));
        }
    }
}

void WorldMapWidget::onFilterChanged(const QString&) {
    refreshAreaList();
}

void WorldMapWidget::onAreaSelected(const worldmap::AreaMarker* area) {
    _selectedMapFile = area != nullptr && !area->mapFiles.empty() ? area->mapFiles.front() : std::string();
    _openMapButton->setEnabled(!_selectedMapFile.empty());
    showPosition(area);

    if (area == nullptr) {
        return;
    }

    // Mirror the click into the list without bouncing back into the view.
    const QSignalBlocker blocker(_areaList);
    for (int row = 0; row < _areaList->count(); ++row) {
        if (_areaList->item(row)->data(AREA_INDEX_ROLE).toInt() == area->index) {
            _areaList->setCurrentRow(row);
            break;
        }
    }
}

void WorldMapWidget::setWritableRoot(std::function<std::optional<std::filesystem::path>()> writableRoot) {
    _writableRoot = std::move(writableRoot);
}

bool WorldMapWidget::passesAreaFilter(const worldmap::AreaMarker& area) const {
    switch (static_cast<StartFilter>(_shownFilter->currentIndex())) {
        case StartFilter::Known:
            if (!area.knownAtStart) {
                return false;
            }
            break;
        case StartFilter::Hidden:
            if (area.knownAtStart) {
                return false;
            }
            break;
        case StartFilter::All:
            break;
    }
    return !_modOnly->isChecked() || area.fromMod;
}

void WorldMapWidget::applyAreaFilter() {
    if (!_scene) {
        return;
    }
    _scene->setAreaFilter([this](const worldmap::AreaMarker& area) { return passesAreaFilter(area); });
    _view->sceneChanged();
    refreshAreaList();

    int shown = 0;
    for (const worldmap::AreaMarker& area : _scene->areas()) {
        shown += _scene->isShown(area) ? 1 : 0;
    }
    const auto total = static_cast<int>(_scene->areas().size());
    _summary->setText(shown == total ? tr("%1 areas").arg(total) : tr("%1 of %2 areas").arg(shown).arg(total));
}

void WorldMapWidget::showPosition(const worldmap::AreaMarker* area) {
    _selectedIndex = area != nullptr ? area->index : -1;
    for (QSpinBox* spin : { _posX, _posY }) {
        const QSignalBlocker blocker(spin);
        spin->setEnabled(area != nullptr);
    }
    const QSignalBlocker blockX(_posX);
    const QSignalBlocker blockY(_posY);
    _posX->setValue(area != nullptr ? area->worldX : 0);
    _posY->setValue(area != nullptr ? area->worldY : 0);

    const QSignalBlocker blockSize(_sizeBox);
    _sizeBox->setEnabled(area != nullptr);
    _sizeBox->setCurrentIndex(area != nullptr ? static_cast<int>(area->size) : -1);
}

void WorldMapWidget::onSizeEdited() {
    const int row = _sizeBox->currentIndex();
    if (!_scene || _selectedIndex < 0 || row < 0) {
        return;
    }
    if (_scene->resizeArea(_selectedIndex, static_cast<CityAreaSize>(row))) {
        _view->sceneChanged();
        updateChangesState();
    }
}

void WorldMapWidget::onPositionEdited() {
    if (!_scene || _selectedIndex < 0) {
        return;
    }
    if (_scene->moveArea(_selectedIndex, _posX->value(), _posY->value())) {
        _view->sceneChanged();
        updateChangesState();
    }
}

void WorldMapWidget::updateChangesState() {
    const int changed = _scene ? _scene->changedAreaCount() : 0;
    _saveButton->setEnabled(changed > 0);
    _revertButton->setEnabled(changed > 0);
    if (changed > 0) {
        _changes->setText(tr("%n area(s) changed, not saved", "", changed));
    }
}

bool WorldMapWidget::hasUnsavedChanges() const {
    return _scene && _scene->changedAreaCount() > 0;
}

bool WorldMapWidget::confirmDiscard() {
    if (!hasUnsavedChanges()) {
        return true;
    }
    const auto choice = QMessageBox::warning(this, tr("World Map"),
        tr("Areas were changed on the world map and not saved. Save city.txt?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (choice == QMessageBox::Save) {
        return saveCity();
    }
    return choice == QMessageBox::Discard;
}

bool WorldMapWidget::saveCity() {
    if (!hasUnsavedChanges()) {
        return true;
    }

    // Over the file the game reads when it lies in a folder; one inside a .dat goes to the
    // writable data folder, where it takes precedence over the archive.
    std::optional<std::filesystem::path> target = _resources.files().diskPath(_scene->cityPath());
    if (!target && _writableRoot) {
        if (const auto root = _writableRoot()) {
            target = *root / std::filesystem::path(_scene->cityPath());
        }
    }
    if (!target) {
        QMessageBox::warning(this, tr("World Map"),
            tr("There is no folder to save city.txt to. Add a writable data folder in Preferences."));
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(target->parent_path(), ec);
    if (std::filesystem::exists(*target, ec)) {
        // The file is the mod's own work, so the version it replaces stays next to it.
        const std::string stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")).toStdString();
        std::filesystem::path backup = *target;
        backup += ".bak-" + stamp;
        std::filesystem::copy_file(*target, backup, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            QMessageBox::warning(this, tr("World Map"),
                tr("Could not back up %1: %2").arg(QString::fromStdWString(target->wstring()), QString::fromStdString(ec.message())));
            return false;
        }
    }

    const std::string text = _scene->cityTextWithMoves();
    std::ofstream out(*target, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    if (!out) {
        QMessageBox::warning(this, tr("World Map"), tr("Could not write %1.").arg(QString::fromStdWString(target->wstring())));
        return false;
    }

    _resources.files().refresh(); // so the next read, and the next reload, see the saved file
    _scene->markSaved(text);
    updateChangesState();
    _changes->setText(tr("Saved to %1. A new game starts with these places; a saved game keeps the ones it was saved with.")
                          .arg(QString::fromStdWString(target->wstring())));
    spdlog::info("World map: saved city.txt to {}", target->string());
    return true;
}

void WorldMapWidget::onAreaActivated(const worldmap::AreaMarker* area) {
    if (area != nullptr && !area->mapFiles.empty()) {
        Q_EMIT openMapRequested(QString::fromStdString(area->mapFiles.front()));
    }
}

void WorldMapWidget::onHovered(int worldX, int worldY, const worldmap::AreaMarker* area) {
    QString text = QStringLiteral("%1, %2").arg(worldX).arg(worldY);
    if (_scene) {
        const std::string terrain = _scene->terrainAt(worldX, worldY);
        if (!terrain.empty()) {
            text += QStringLiteral(" · %1").arg(QString::fromStdString(terrain));
        }
    }
    if (area != nullptr) {
        text += QStringLiteral(" · %1").arg(QString::fromStdString(area->label()));
    }
    _status->setText(text);
}

} // namespace geck
