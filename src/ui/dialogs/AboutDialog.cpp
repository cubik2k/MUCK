#include "AboutDialog.h"

#include <QApplication>
#include <QIcon>
#include <QFont>
#include <QPixmap>

#include <algorithm>

#include "version.h"
#include "Application.h"
#include "ui/theme/ThemeManager.h"

namespace geck {

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent)
    , _mainLayout(nullptr)
    , _contentLayout(nullptr)
    , _textLayout(nullptr)
    , _buttonLayout(nullptr)
    , _iconLabel(nullptr)
    , _titleLabel(nullptr)
    , _descriptionLabel(nullptr)
    , _okButton(nullptr) {
    setupUI();
}

void AboutDialog::setupUI() {
    setWindowTitle("About");
    setModal(true);

    _mainLayout = new QVBoxLayout(this);
    _mainLayout->setContentsMargins(ui::constants::DIALOG_PADDING, ui::constants::DIALOG_PADDING,
        ui::constants::DIALOG_PADDING, ui::constants::DIALOG_PADDING);
    _mainLayout->setSpacing(ui::constants::SPACING_DIALOG);

    createContent();
    createButtons();

    // As tall as the text needs at this width, whatever the font.
    const int width = ui::constants::dialog_sizes::ABOUT_WIDTH;
    setFixedSize(width, std::max(ui::constants::dialog_sizes::ABOUT_HEIGHT, _mainLayout->totalHeightForWidth(width)));
}

void AboutDialog::createContent() {
    _contentLayout = new QHBoxLayout();
    _contentLayout->setSpacing(ui::constants::SPACING_DIALOG);

    _iconLabel = new QLabel();
    _iconLabel->setFixedSize(ui::constants::sizes::ICON_SIZE_LARGE, ui::constants::sizes::ICON_SIZE_LARGE);
    _iconLabel->setScaledContents(true);

    std::filesystem::path iconPath = Application::getResourcesPath() / "icon.png";
    QPixmap iconPixmap(QString::fromStdString(iconPath.string()));
    if (!iconPixmap.isNull()) {
        _iconLabel->setPixmap(iconPixmap.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        // Fall back to the application window icon
        QIcon appIcon = QApplication::windowIcon();
        if (!appIcon.isNull()) {
            _iconLabel->setPixmap(appIcon.pixmap(64, 64));
        }
    }

    _textLayout = new QVBoxLayout();
    _textLayout->setSpacing(ui::constants::SPACING_NORMAL);

    _titleLabel = new QLabel();
    _titleLabel->setText(QString("%1 %2 (%3)").arg(geck::version::displayName, geck::version::string, geck::version::edition));
    QFont titleFont = _titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 4);
    _titleLabel->setFont(titleFont);

    _descriptionLabel = new QLabel();
    _descriptionLabel->setText(QString("The %1 for Fallout 2: a map editor with the tools to make a mod's maps, art, "
                                       "critters and world.<br><br>"
                                       "This is <a href=\"https://github.com/cubik2k/MUCK\">a modified version by cubik2k</a>. It adds:"
                                       "<ul>"
                                       "<li>a selection filter by kind: critters, scenery, items, walls, exit grids, blockers</li>"
                                       "<li>a wall or fence selected with a double-click, all that is joined to it with a third</li>"
                                       "<li>the floor of a room selected with a double-click, the building's with a third</li>"
                                       "<li>light sources that can be seen and clicked</li>"
                                       "<li>scroll blocker rectangles that follow the drawn box (B; Esc ends it)</li>"
                                       "<li>Ctrl+1 to Ctrl+3 for the map's elevations</li>"
                                       "<li>the Selection panel on the right-click menu</li>"
                                       "<li>a mod's files read whatever the case of their names</li>"
                                       "</ul>"
                                       "With fixes from gecko and by <a href=\"https://github.com/cambragol/MUCK\">cambragol</a>; "
                                       "CHANGES.md lists them all.<br><br>"
                                       "Made from <a href=\"https://github.com/HogLord69/MUCK\">M.U.C.K.</a> by HogLord69, "
                                       "which is built on <a href=\"https://github.com/JanSimek/gecko\">gecko</a>, Jan Simek's "
                                       "Fallout 2 map editor. M.U.C.K. was named by "
                                       "<a href=\"https://www.youtube.com/@golbolco\">Golbolco</a>, who has advised on its tools."
                                       "<br><br>Licensed under the "
                                       "<a href=\"https://www.apache.org/licenses/LICENSE-2.0\">Apache License 2.0</a>.")
            .arg(geck::version::fullName));
    _descriptionLabel->setTextFormat(Qt::RichText);
    _descriptionLabel->setOpenExternalLinks(true);
    _descriptionLabel->setWordWrap(true);

    QLabel* buildInfoLabel = new QLabel();
    buildInfoLabel->setText("Built with Qt6, SFML, and ❤️");
    buildInfoLabel->setStyleSheet(ui::theme::styles::mutedText());

    _textLayout->addWidget(_titleLabel);
    _textLayout->addWidget(_descriptionLabel);
    _textLayout->addStretch();
    _textLayout->addWidget(buildInfoLabel);

    _contentLayout->addWidget(_iconLabel);
    _contentLayout->addLayout(_textLayout);

    _mainLayout->addLayout(_contentLayout);
}

void AboutDialog::createButtons() {
    _buttonLayout = new QHBoxLayout();
    _buttonLayout->addStretch();

    _okButton = new QPushButton("OK");
    _okButton->setDefault(true);
    _okButton->setMinimumWidth(ui::constants::BUTTON_MIN_WIDTH);

    connect(_okButton, &QPushButton::clicked, this, &QDialog::accept);

    _buttonLayout->addWidget(_okButton);
    _mainLayout->addLayout(_buttonLayout);
}

} // namespace geck