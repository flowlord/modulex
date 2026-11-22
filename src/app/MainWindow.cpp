#include "MainWindow.h"

#include "IconsPanel.h"
#include "OsaiFormat.h"
#include "PalettePanel.h"
#include "ParamForm.h"
#include "Randomizer.h"
#include "PreviewComposer.h"
#include "PreviewView.h"
#include "ThemePackage.h"
#include "ThemeValidator.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTextDocumentFragment>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

namespace ligt {

namespace {
QString themesDir()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(QStringLiteral("OSAI Them"));
}
} // namespace

MainWindow::MainWindow(RendererPreference preference, QWidget *parent) : QMainWindow(parent)
{
    m_service = new RenderService(preference);
    m_service->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_service, &QObject::deleteLater);
    connect(m_service, &RenderService::rendererReady, this, [this](const QString &name, bool gpu, const QString &log) {
        m_renderer->setText((gpu ? QStringLiteral("⚡ ") : QStringLiteral("⚠ ")) + name);
        m_renderer->setToolTip(log.isEmpty() ? name : log);
    });
    connect(m_service, &RenderService::previewReady, this, &MainWindow::onPreview);
    connect(m_service, &RenderService::exportProgress, this, [this](int done, int total, const QString &step) {
        if (m_progress) {
            m_progress->setMaximum(total);
            m_progress->setValue(done);
            m_progress->setLabelText(step);
        }
    });
    connect(m_service, &RenderService::exportFinished, this, [this](BuildResultPtr r) {
        if (m_progress) {
            m_progress->close();
            m_progress->deleteLater();
            m_progress = nullptr;
        }
        QString html;
        if (r->ok) {
            html += QStringLiteral("<h3 style='color:#3ccf7a'>✔ Them exporté et conforme à OSAI 22</h3>");
            html += QStringLiteral("<p><b>%1</b><br>%2 octets · SHA-256 <code>%3</code><br>%4 fichiers en %5 s</p>")
                        .arg(QDir::toNativeSeparators(r->path).toHtmlEscaped())
                        .arg(r->bytes)
                        .arg(r->sha256)
                        .arg(r->files.size())
                        .arg(QString::number(r->seconds, 'f', 2));
            html += QStringLiteral("<p>Installer dans OSAI : copier le fichier dans <code>~/.local/share/osai/themes/</code> "
                                   "(ou <code>themes/</code> du kit), puis Paramètres → Recharger les Them.</p>");
        } else {
            html += QStringLiteral("<h3 style='color:#ff6b6b'>✖ Export refusé</h3><p>%1</p>").arg(r->error.toHtmlEscaped());
        }
        if (!r->warnings.isEmpty()) {
            html += QStringLiteral("<h4>Attention</h4><ul>");
            for (const QString &w : r->warnings)
                html += QStringLiteral("<li>%1</li>").arg(w.toHtmlEscaped());
            html += QStringLiteral("</ul>");
        }
        if (!r->validation.issues.empty()) {
            html += QStringLiteral("<h4>Validation OSAI 22 — %1</h4><ul>").arg(r->validation.summary().toHtmlEscaped());
            for (const ValidationIssue &i : r->validation.issues)
                html += QStringLiteral("<li><b>%1</b> — %2</li>").arg(severityLabel(i.severity), i.message.toHtmlEscaped());
            html += QStringLiteral("</ul>");
        }
        m_exportLog->setPlainText(QTextDocumentFragment::fromHtml(html).toPlainText());
        showReport(r->ok ? QStringLiteral("Them exporté") : QStringLiteral("Export refusé"), html);
        if (r->ok)
            statusBar()->showMessage(QStringLiteral("Them exporté : %1").arg(QDir::toNativeSeparators(r->path)), 8000);
    });
    m_thread.setObjectName(QStringLiteral("LIGT rendu"));
    m_thread.start();
    QMetaObject::invokeMethod(m_service, &RenderService::initialize, Qt::QueuedConnection);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(45); // regroupe les mouvements de curseur
    connect(&m_debounce, &QTimer::timeout, this, &MainWindow::requestPreview);

    buildUi();
    buildMenus();
    setRecipe(Recipe::defaults(), QString());
    resize(1500, 900);
}

MainWindow::~MainWindow()
{
    m_thread.quit();
    m_thread.wait();
}

QWidget *MainWindow::scrollable(QWidget *content)
{
    auto *area = new QScrollArea;
    area->setWidget(content);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    return area;
}

void MainWindow::buildUi()
{
    m_preview = new PreviewView(this);
    setCentralWidget(m_preview);

    auto *tabs = new QTabWidget;
    m_tabs = tabs;
    tabs->setDocumentMode(true);

    // --- Them : identité et fond ---
    auto *themeTab = new QWidget;
    auto *tv = new QVBoxLayout(themeTab);
    auto *idBox = new QWidget;
    auto *form = new QFormLayout(idBox);
    m_name = new QLineEdit;
    m_id = new QLineEdit;
    m_id->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[A-Za-z0-9][A-Za-z0-9._-]{0,63}")), m_id));
    m_author = new QLineEdit;
    m_description = new QLineEdit;
    m_metaError = new QLabel;
    m_metaError->setStyleSheet(QStringLiteral("color:#ff6b6b"));
    m_metaError->setWordWrap(true);
    form->addRow(QStringLiteral("Nom"), m_name);
    form->addRow(QStringLiteral("Identifiant"), m_id);
    form->addRow(QStringLiteral("Auteur"), m_author);
    form->addRow(QStringLiteral("Description"), m_description);
    form->addRow(m_metaError);
    auto *wallRow = new QWidget;
    auto *wh = new QHBoxLayout(wallRow);
    wh->setContentsMargins(0, 0, 0, 0);
    m_wallpaper = new QLineEdit;
    m_wallpaper->setReadOnly(true);
    m_wallpaper->setPlaceholderText(QStringLiteral("aucune image : fond généré"));
    auto *browse = new QToolButton;
    browse->setText(QStringLiteral("Importer…"));
    auto *clear = new QToolButton;
    clear->setText(QStringLiteral("✕"));
    wh->addWidget(m_wallpaper, 1);
    wh->addWidget(browse);
    wh->addWidget(clear);
    form->addRow(QStringLiteral("Fond d'écran"), wallRow);
    tv->addWidget(idBox);
    auto *wallForm = new ParamForm({QStringLiteral("Fond d'écran")});
    m_forms.push_back(wallForm);
    tv->addWidget(wallForm);
    tabs->addTab(scrollable(themeTab), QStringLiteral("Them"));

    connect(m_name, &QLineEdit::textEdited, this, [this](const QString &t) {
        const bool followId = m_recipe.meta.id == suggestThemeId(m_recipe.meta.name) || m_recipe.meta.id == QLatin1String("mon-theme");
        m_recipe.meta.name = t;
        if (followId) {
            m_recipe.meta.id = suggestThemeId(t);
            m_id->setText(m_recipe.meta.id);
        }
        changed();
    });
    connect(m_id, &QLineEdit::textEdited, this, [this](const QString &t) {
        m_recipe.meta.id = t.toLower();
        changed();
    });
    connect(m_author, &QLineEdit::textEdited, this, [this](const QString &t) {
        m_recipe.meta.author = t;
        changed();
    });
    connect(m_description, &QLineEdit::textEdited, this, [this](const QString &t) {
        m_recipe.meta.description = t;
        changed();
    });
    connect(browse, &QToolButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Fond d'écran"), QString(),
                                                          QStringLiteral("Images (*.jpg *.jpeg *.png *.webp *.bmp *.tif *.tiff)"));
        if (path.isEmpty())
            return;
        m_recipe.wallpaperFile = path;
        m_recipe.params.set(QStringLiteral("wall_source"), QStringLiteral("image"));
        refreshForms();
        changed();
    });
    connect(clear, &QToolButton::clicked, this, [this]() {
        m_recipe.wallpaperFile.clear();
        if (m_recipe.params.choice(QStringLiteral("wall_source")) == QLatin1String("image"))
            m_recipe.params.set(QStringLiteral("wall_source"), QStringLiteral("aurora"));
        refreshForms();
        changed();
    });

    // --- Couleurs : système de couleurs opposées ---
    auto *colorTab = new QWidget;
    auto *cv = new QVBoxLayout(colorTab);
    auto *colorForm = new ParamForm({QStringLiteral("Couleurs")});
    m_forms.push_back(colorForm);
    cv->addWidget(colorForm);
    m_palette = new PalettePanel;
    cv->addWidget(m_palette);
    tabs->addTab(scrollable(colorTab), QStringLiteral("Couleurs"));
    connect(m_palette, &PalettePanel::pinChanged, this, [this](Token t, bool pinned, Rgba c) {
        if (pinned)
            m_recipe.pins[t] = c;
        else
            m_recipe.pins.erase(t);
        changed();
    });
    connect(m_palette, &PalettePanel::copyManifestColors, this, [this]() {
        if (!m_last)
            return;
        QJsonObject colors;
        for (int i = 0; i < kTokenCount; ++i)
            colors.insert(QString::fromLatin1(tokenKey(tokenAt(i))), color::toHex(m_last->palette.palette.c[size_t(i)]));
        QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("colors"), colors}}).toJson()));
        statusBar()->showMessage(QStringLiteral("Bloc « colors » copié."), 4000);
    });

    // --- Effets : forme, matière, lumière, pictogramme, ombre, filtres ---
    auto *fxTab = new QWidget;
    auto *fv = new QVBoxLayout(fxTab);
    auto *fxBar = new QHBoxLayout;
    auto *randomBtn = new QPushButton(QStringLiteral("🎲 Aléatoire"));
    randomBtn->setToolTip(QStringLiteral("Tire au hasard une combinaison harmonieuse de forme, matière, lumière, "
                                         "pictogramme, ombre et filtre (Ctrl+R). Couleurs, fond et export sont conservés."));
    randomBtn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    auto *resetFx = new QPushButton(QStringLiteral("↺ Tout réinitialiser"));
    resetFx->setToolTip(QStringLiteral("Remet tous les réglages d'effets à leur valeur par défaut."));
    m_undoFx = new QPushButton(QStringLiteral("Annuler"));
    m_undoFx->setToolTip(QStringLiteral("Revient aux effets précédents (avant un tirage ou une réinitialisation)."));
    m_undoFx->setEnabled(false);
    fxBar->addWidget(randomBtn);
    fxBar->addWidget(resetFx);
    fxBar->addWidget(m_undoFx);
    fxBar->addStretch(1);
    fv->addLayout(fxBar);
    auto *fxForm = new ParamForm(effectGroups());
    m_forms.push_back(fxForm);
    fv->addWidget(fxForm);
    tabs->addTab(scrollable(fxTab), QStringLiteral("Effets"));
    auto applyEffects = [this](const ParamValues &next, const QString &message) {
        m_fxHistory.push_back(m_recipe.params);
        if (m_fxHistory.size() > 30)
            m_fxHistory.erase(m_fxHistory.begin());
        m_undoFx->setEnabled(true);
        m_recipe.params = next;
        refreshForms();
        changed();
        statusBar()->showMessage(message, 5000);
    };
    connect(randomBtn, &QPushButton::clicked, this, [applyEffects, this]() {
        const quint64 seed = QRandomGenerator::global()->generate64();
        const ParamValues next = randomizeEffects(m_recipe.params, seed);
        applyEffects(next, QStringLiteral("Effets tirés au hasard : %1, forme %2 (graine %3).")
                               .arg(next.choice(QStringLiteral("material")), next.choice(QStringLiteral("shape")))
                               .arg(seed));
    });
    connect(resetFx, &QPushButton::clicked, this, [applyEffects, this]() {
        applyEffects(resetGroups(m_recipe.params, effectGroups()), QStringLiteral("Effets réinitialisés."));
    });
    connect(m_undoFx, &QPushButton::clicked, this, [this]() {
        if (m_fxHistory.empty())
            return;
        m_recipe.params = m_fxHistory.back();
        m_fxHistory.pop_back();
        m_undoFx->setEnabled(!m_fxHistory.empty());
        refreshForms();
        changed();
    });

    // --- Icônes ---
    m_icons = new IconsPanel;
    tabs->addTab(m_icons, QStringLiteral("Icônes"));
    connect(m_icons, &IconsPanel::glyphChanged, this, [this](const QString &slot, const GlyphOverride &ov) {
        if (ov.isEmpty())
            m_recipe.glyphs.erase(slot);
        else
            m_recipe.glyphs[slot] = ov;
        changed();
    });
    connect(m_icons, &IconsPanel::logoChanged, this, [this](const QString &path) {
        m_recipe.logoFile = path;
        m_icons->setRecipe(m_recipe);
        changed();
    });

    // --- Export ---
    auto *exportTab = new QWidget;
    auto *ev = new QVBoxLayout(exportTab);
    auto *exportForm = new ParamForm({QStringLiteral("Export")});
    m_forms.push_back(exportForm);
    ev->addWidget(exportForm);
    auto *exportBtn = new QPushButton(QStringLiteral("Exporter le Them (.them)…"));
    exportBtn->setDefault(true);
    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::exportTheme);
    ev->addWidget(exportBtn);
    auto *target = new QLabel(QStringLiteral("Cible : OSAI 22.0.0 — format .them 2, shell_major %1 et cible « %2 » "
                                             "(ou %3 et « %4 » en mode compatible OSAI 21). Chaque paquet est validé selon les "
                                             "règles du ThemeManager d'OSAI 22 avant écriture ; aucun ancien nom de fichier n'est inclus.")
                                  .arg(osai::kShellMajor)
                                  .arg(QString::fromLatin1(osai::kTarget))
                                  .arg(osai::kCompatShellMajor)
                                  .arg(QString::fromLatin1(osai::kCompatTarget)));
    target->setWordWrap(true);
    ev->addWidget(target);
    m_exportLog = new QPlainTextEdit;
    m_exportLog->setReadOnly(true);
    m_exportLog->setPlaceholderText(QStringLiteral("Rapport du dernier export"));
    ev->addWidget(m_exportLog, 1);
    tabs->addTab(scrollable(exportTab), QStringLiteral("Export"));

    for (ParamForm *f : m_forms)
        connect(f, &ParamForm::valueChanged, this, [this](const QString &key, const QVariant &value) {
            m_recipe.params.set(key, value);
            changed();
        });

    auto *dock = new QDockWidget(QStringLiteral("Réglages"), this);
    dock->setObjectName(QStringLiteral("settings"));
    dock->setFeatures(QDockWidget::DockWidgetMovable);
    dock->setWidget(tabs);
    dock->setMinimumWidth(460);
    addDockWidget(Qt::LeftDockWidgetArea, dock);

    // --- barre d'outils ---
    auto *tb = addToolBar(QStringLiteral("Aperçu"));
    tb->setObjectName(QStringLiteral("preview"));
    tb->setMovable(false);
    tb->addWidget(new QLabel(QStringLiteral(" Scène ")));
    m_scene = new QComboBox;
    for (PreviewScene s : allScenes())
        m_scene->addItem(sceneLabel(s), int(s));
    tb->addWidget(m_scene);
    tb->addWidget(new QLabel(QStringLiteral("  Écran ")));
    m_resolution = new QComboBox;
    for (const auto &[label, size] : std::vector<std::pair<QString, QSize>>{
             {QStringLiteral("1280 × 720 (fenêtre OSAI)"), {1280, 720}},
             {QStringLiteral("1920 × 1080"), {1920, 1080}},
             {QStringLiteral("2560 × 1440"), {2560, 1440}},
             {QStringLiteral("1366 × 768"), {1366, 768}},
             {QStringLiteral("1920 × 1200 (16:10)"), {1920, 1200}},
             {QStringLiteral("3840 × 2160"), {3840, 2160}}})
        m_resolution->addItem(label, size);
    tb->addWidget(m_resolution);
    auto *actual = tb->addAction(QStringLiteral("Taille réelle"));
    actual->setCheckable(true);
    connect(actual, &QAction::toggled, m_preview, &PreviewView::setActualSize);
    tb->addSeparator();
    auto *savePreview = tb->addAction(QStringLiteral("Enregistrer l'aperçu…"));
    connect(savePreview, &QAction::triggered, this, [this]() {
        if (m_preview->image().isNull())
            return;
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Enregistrer l'aperçu"),
                                                          m_recipe.meta.id + QStringLiteral("-apercu.png"), QStringLiteral("PNG (*.png)"));
        if (!path.isEmpty())
            m_preview->image().save(path);
    });
    auto *copyPreview = tb->addAction(QStringLiteral("Copier l'aperçu"));
    connect(copyPreview, &QAction::triggered, this, [this]() { QApplication::clipboard()->setImage(m_preview->image()); });
    connect(m_scene, &QComboBox::currentIndexChanged, this, [this](int) { requestPreview(); });
    connect(m_resolution, &QComboBox::currentIndexChanged, this, [this](int) { requestPreview(); });

    m_renderer = new QLabel(QStringLiteral("Initialisation du rendu…"));
    m_status = new QLabel;
    statusBar()->addWidget(m_renderer);
    statusBar()->addPermanentWidget(m_status);
}

void MainWindow::buildMenus()
{
    QMenu *file = menuBar()->addMenu(QStringLiteral("&Fichier"));
    auto *newAct = file->addAction(QStringLiteral("&Nouveau"), QKeySequence::New, this, [this]() {
        if (maybeSave())
            setRecipe(Recipe::defaults(), QString());
    });
    Q_UNUSED(newAct);
    file->addAction(QStringLiteral("&Ouvrir… (projet ou .them)"), QKeySequence::Open, this, [this]() {
        if (!maybeSave())
            return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Ouvrir"), QString(),
                                                          QStringLiteral("Projets LIGT et Them (*.ligt.json *.json *.them)"));
        if (!path.isEmpty())
            openPath(path);
    });
    m_recentMenu = file->addMenu(QStringLiteral("Fichiers &récents"));
    rebuildRecentMenu();
    file->addAction(QStringLiteral("&Enregistrer"), QKeySequence::Save, this, [this]() { save(false); });
    file->addAction(QStringLiteral("Enregistrer &sous…"), QKeySequence::SaveAs, this, [this]() { save(true); });
    file->addSeparator();
    file->addAction(QStringLiteral("E&xporter le Them…"), QKeySequence(Qt::CTRL | Qt::Key_E), this, &MainWindow::exportTheme);
    file->addAction(QStringLiteral("&Valider un .them…"), QKeySequence(Qt::CTRL | Qt::Key_T), this, &MainWindow::validateFile);
    file->addSeparator();
    file->addAction(QStringLiteral("&Quitter"), QKeySequence::Quit, this, &QWidget::close);

    QMenu *view = menuBar()->addMenu(QStringLiteral("&Aperçu"));
    int n = 1;
    for (PreviewScene s : allScenes()) {
        view->addAction(sceneLabel(s), QKeySequence(Qt::CTRL | (Qt::Key_0 + n++)), this,
                        [this, s]() { m_scene->setCurrentIndex(m_scene->findData(int(s))); });
    }
    view->addSeparator();
    view->addAction(QStringLiteral("Rafraîchir"), QKeySequence::Refresh, this, &MainWindow::requestPreview);

    QMenu *help = menuBar()->addMenu(QStringLiteral("&Aide"));
    help->addAction(QStringLiteral("À propos de LIGT"), this, [this]() {
        QMessageBox::about(this, QStringLiteral("LIGT"),
                           QStringLiteral("<h3>LIGT %1</h3><p>Logiciel Interne Générateur de Thèmes OSAI (ex-Modulex).</p>"
                                          "<p>Them pour OSAI 22 (format 2, shell_major %2). Effets Métal (motif « liquid metal » "
                                          "du Studio des effets d'osai-ui), verre liquide, verre givré et verre transparent, "
                                          "rendus par Direct3D 11.</p><p>Notices de tiers : THIRD_PARTY_NOTICES.md.</p>")
                               .arg(QStringLiteral(LIGT_VERSION))
                               .arg(osai::kShellMajor));
    });
}

void MainWindow::setRecipe(const Recipe &recipe, const QString &path)
{
    m_recipe = recipe;
    m_path = path;
    m_dirty = false;
    refreshForms();
    updateTitle();
    requestPreview();
}

void MainWindow::refreshForms()
{
    m_name->setText(m_recipe.meta.name);
    m_id->setText(m_recipe.meta.id);
    m_author->setText(m_recipe.meta.author);
    m_description->setText(m_recipe.meta.description);
    m_wallpaper->setText(QDir::toNativeSeparators(m_recipe.wallpaperFile));
    for (ParamForm *f : m_forms)
        f->setValues(m_recipe.params);
    m_icons->setRecipe(m_recipe);
    m_metaError->setText(m_recipe.metaError());
}

void MainWindow::changed()
{
    m_dirty = true;
    m_metaError->setText(m_recipe.metaError());
    updateTitle();
    m_debounce.start();
}

QSize MainWindow::previewSize() const
{
    const QSize s = m_resolution->currentData().toSize();
    return s.isValid() ? s : QSize(1280, 720);
}

void MainWindow::requestPreview()
{
    m_debounce.stop();
    ++m_generation;
    m_service->markLatest(m_generation);
    m_preview->setBusy(true);
    auto recipe = std::make_shared<const Recipe>(m_recipe);
    QMetaObject::invokeMethod(m_service, "requestPreview", Qt::QueuedConnection, Q_ARG(ligt::RecipePtr, recipe),
                              Q_ARG(int, m_scene->currentData().toInt()), Q_ARG(QSize, previewSize()),
                              Q_ARG(quint64, m_generation));
}

void MainWindow::onPreview(PreviewOutcomePtr outcome)
{
    if (outcome->generation != m_generation)
        return; // résultat dépassé par une modification plus récente
    m_last = outcome;
    m_preview->setBusy(false);
    m_preview->setImage(outcome->image);
    m_palette->showSolved(outcome->palette, m_recipe.pins);
    m_palette->setIconContrast(outcome->inkContrast);
    m_icons->setIcons(outcome->icons);
    const int fails = outcome->palette.report.failures();
    m_status->setText(QStringLiteral("%1 · rendu en %2 ms · lisibilité %3")
                          .arg(outcome->palette.light ? QStringLiteral("thème clair") : QStringLiteral("thème sombre"))
                          .arg(outcome->milliseconds)
                          .arg(fails == 0 ? QStringLiteral("✔") : QStringLiteral("✖ %1 règle(s)").arg(fails)));
    if (!outcome->warnings.isEmpty())
        statusBar()->showMessage(outcome->warnings.join(QStringLiteral(" · ")), 6000);
    if (!m_smokeCapture.isEmpty()) {
        const QString path = m_smokeCapture;
        m_smokeCapture.clear();
        QTimer::singleShot(200, this, [this, path]() {
            // Capture principale, puis une capture par onglet de réglages.
            bool ok = grab().save(path);
            const QFileInfo fi(path);
            for (int i = 1; i < m_tabs->count(); ++i) {
                m_tabs->setCurrentIndex(i);
                // Mise en page de l'onglet affiché avant la capture.
                for (int pass = 0; pass < 3; ++pass) {
                    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                    QApplication::processEvents();
                }
                ok = grab().save(fi.dir().filePath(QStringLiteral("%1-%2.%3").arg(fi.completeBaseName()).arg(i).arg(fi.suffix()))) && ok;
            }
            m_dirty = false;
            QApplication::exit(ok && !m_preview->image().isNull() ? 0 : 3);
        });
    }
}

void MainWindow::smokeTest(const QString &capturePath)
{
    m_smokeCapture = capturePath;
    // Filet de sécurité : échec si aucun aperçu n'arrive en 5 minutes.
    QTimer::singleShot(300000, this, []() { QApplication::exit(4); });
}

bool MainWindow::openPath(const QString &path)
{
    QString error;
    QStringList warnings;
    std::optional<Recipe> r;
    if (path.endsWith(QLatin1String(".them"), Qt::CaseInsensitive)) {
        const QString work = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("imports"));
        r = importTheme(path, work, &warnings, &error);
    } else {
        r = Recipe::load(path, &error, &warnings);
    }
    if (!r) {
        QMessageBox::warning(this, QStringLiteral("Ouverture impossible"), error);
        return false;
    }
    setRecipe(*r, path.endsWith(QLatin1String(".them"), Qt::CaseInsensitive) ? QString() : path);
    addRecent(path);
    if (!warnings.isEmpty())
        statusBar()->showMessage(warnings.join(QStringLiteral(" · ")), 8000);
    return true;
}

bool MainWindow::save(bool askPath)
{
    QString path = m_path;
    if (askPath || path.isEmpty()) {
        QDir().mkpath(themesDir());
        path = QFileDialog::getSaveFileName(this, QStringLiteral("Enregistrer le projet"),
                                            QDir(themesDir()).filePath(m_recipe.meta.id + QStringLiteral(".ligt.json")),
                                            QStringLiteral("Projet LIGT (*.ligt.json)"));
        if (path.isEmpty())
            return false;
    }
    QString error;
    if (!m_recipe.save(path, &error)) {
        QMessageBox::warning(this, QStringLiteral("Enregistrement impossible"), error);
        return false;
    }
    m_path = path;
    m_dirty = false;
    addRecent(path);
    updateTitle();
    statusBar()->showMessage(QStringLiteral("Projet enregistré."), 3000);
    return true;
}

bool MainWindow::maybeSave()
{
    if (!m_dirty)
        return true;
    const auto answer = QMessageBox::question(this, QStringLiteral("Projet modifié"),
                                              QStringLiteral("Enregistrer les modifications du projet « %1 » ?").arg(m_recipe.meta.name),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (answer == QMessageBox::Cancel)
        return false;
    return answer == QMessageBox::Discard || save(false);
}

void MainWindow::exportTheme()
{
    if (const QString e = m_recipe.metaError(); !e.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Identité du Them"), e);
        return;
    }
    QDir().mkpath(themesDir());
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exporter le Them"),
                                                      QDir(themesDir()).filePath(m_recipe.meta.id + QStringLiteral(".them")),
                                                      QStringLiteral("Them OSAI (*.them)"));
    if (path.isEmpty())
        return;
    m_progress = new QProgressDialog(QStringLiteral("Préparation…"), QString(), 0, 6, this);
    m_progress->setWindowTitle(QStringLiteral("Export du Them"));
    m_progress->setWindowModality(Qt::WindowModal);
    m_progress->setMinimumDuration(0);
    m_progress->show();
    auto recipe = std::make_shared<const Recipe>(m_recipe);
    QMetaObject::invokeMethod(m_service, "requestExport", Qt::QueuedConnection, Q_ARG(ligt::RecipePtr, recipe), Q_ARG(QString, path));
}

void MainWindow::validateFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Valider un Them"), themesDir(), QStringLiteral("Them OSAI (*.them)"));
    if (path.isEmpty())
        return;
    auto *watcher = new QFutureWatcher<ValidationReport>(this);
    connect(watcher, &QFutureWatcher<ValidationReport>::finished, this, [this, watcher, path]() {
        const ValidationReport v = watcher->result();
        watcher->deleteLater();
        QString html = QStringLiteral("<h3 style='color:%1'>%2</h3><p>%3<br>id <b>%4</b> · format %5 · shell_major %6 · %7 fichiers<br>"
                                      "SHA-256 <code>%8</code></p><ul>")
                           .arg(v.accepted() ? QStringLiteral("#3ccf7a") : QStringLiteral("#ff6b6b"), v.summary().toHtmlEscaped(),
                                QDir::toNativeSeparators(path).toHtmlEscaped(), v.themeId.toHtmlEscaped())
                           .arg(v.formatVersion)
                           .arg(v.shellMajor)
                           .arg(v.files.size())
                           .arg(v.sha256);
        for (const ValidationIssue &i : v.issues)
            html += QStringLiteral("<li><b>%1</b> — %2</li>").arg(severityLabel(i.severity), i.message.toHtmlEscaped());
        html += QStringLiteral("</ul>");
        showReport(QStringLiteral("Validation OSAI 22"), html);
    });
    watcher->setFuture(QtConcurrent::run([path]() { return validateThemeFile(path); }));
}

void MainWindow::showReport(const QString &title, const QString &html)
{
    auto *dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(title);
    auto *v = new QVBoxLayout(dlg);
    auto *text = new QTextBrowser(dlg);
    text->setHtml(html);
    text->setOpenExternalLinks(true);
    v->addWidget(text);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dlg);
    auto *folder = buttons->addButton(QStringLiteral("Ouvrir le dossier des Them"), QDialogButtonBox::ActionRole);
    connect(folder, &QPushButton::clicked, dlg, []() { QDesktopServices::openUrl(QUrl::fromLocalFile(themesDir())); });
    connect(buttons, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    v->addWidget(buttons);
    dlg->resize(720, 520);
    dlg->show();
}

void MainWindow::updateTitle()
{
    setWindowTitle(QStringLiteral("%1%2 — LIGT").arg(m_recipe.meta.name, m_dirty ? QStringLiteral(" •") : QString()));
}

void MainWindow::addRecent(const QString &path)
{
    QSettings s;
    QStringList list = s.value(QStringLiteral("recent")).toStringList();
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > 8)
        list.removeLast();
    s.setValue(QStringLiteral("recent"), list);
    rebuildRecentMenu();
}

void MainWindow::rebuildRecentMenu()
{
    m_recentMenu->clear();
    const QStringList list = QSettings().value(QStringLiteral("recent")).toStringList();
    for (const QString &p : list)
        m_recentMenu->addAction(QDir::toNativeSeparators(p), this, [this, p]() {
            if (maybeSave())
                openPath(p);
        });
    m_recentMenu->setEnabled(!list.isEmpty());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (maybeSave())
        event->accept();
    else
        event->ignore();
}

} // namespace ligt
