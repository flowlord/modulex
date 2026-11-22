// MainWindow.h — fenêtre principale de LIGT : réglages à gauche, aperçu fidèle
// d'OSAI 22 au centre, export .them validé.
#pragma once

#include "Recipe.h"
#include "RenderService.h"

#include <QMainWindow>
#include <QThread>
#include <QTimer>

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressDialog;
class QTabWidget;
class QPlainTextEdit;
class QPushButton;

namespace ligt {

class IconsPanel;
class PalettePanel;
class ParamForm;
class PreviewView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(RendererPreference preference, QWidget *parent = nullptr);
    ~MainWindow() override;
    bool openPath(const QString &path);
    // Capture la fenêtre dès le premier aperçu rendu, puis quitte (CI).
    void smokeTest(const QString &capturePath);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void buildMenus();
    QWidget *scrollable(QWidget *content);
    void setRecipe(const Recipe &recipe, const QString &path);
    void refreshForms();
    void changed();          // le projet a changé : aperçu différé
    void requestPreview();
    void onPreview(PreviewOutcomePtr outcome);
    bool maybeSave();
    bool save(bool askPath);
    void exportTheme();
    void validateFile();
    void showReport(const QString &title, const QString &html);
    void updateTitle();
    void addRecent(const QString &path);
    void rebuildRecentMenu();
    QSize previewSize() const;

    Recipe m_recipe;
    QString m_path;
    bool m_dirty = false;
    quint64 m_generation = 0;
    PreviewOutcomePtr m_last;

    QThread m_thread;
    RenderService *m_service = nullptr;
    QTimer m_debounce;

    PreviewView *m_preview = nullptr;
    QComboBox *m_scene = nullptr;
    QComboBox *m_resolution = nullptr;
    QLabel *m_renderer = nullptr;
    QLabel *m_status = nullptr;
    QLineEdit *m_id = nullptr;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_author = nullptr;
    QLineEdit *m_description = nullptr;
    QLineEdit *m_wallpaper = nullptr;
    QLabel *m_metaError = nullptr;
    std::vector<ParamForm *> m_forms;
    PalettePanel *m_palette = nullptr;
    IconsPanel *m_icons = nullptr;
    QMenu *m_recentMenu = nullptr;
    QProgressDialog *m_progress = nullptr;
    QPlainTextEdit *m_exportLog = nullptr;
    QTabWidget *m_tabs = nullptr;
    QString m_smokeCapture;
    QPushButton *m_undoFx = nullptr;
    std::vector<ParamValues> m_fxHistory; // effets précédents (Aléatoire, Tout réinitialiser)
};

} // namespace ligt
