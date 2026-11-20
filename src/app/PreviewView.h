// PreviewView.h — affichage de l'aperçu : image mise à l'échelle une seule fois
// par taille de fenêtre (pas de redimensionnement à chaque rafraîchissement).
#pragma once

#include <QImage>
#include <QPixmap>
#include <QWidget>

namespace ligt {

class PreviewView : public QWidget {
    Q_OBJECT
public:
    explicit PreviewView(QWidget *parent = nullptr);
    void setImage(const QImage &image);
    void setBusy(bool busy);
    void setActualSize(bool actual);
    const QImage &image() const { return m_image; }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void rescale();
    QImage m_image;
    QPixmap m_scaled;
    QRect m_target;
    bool m_busy = false;
    bool m_actual = false;
};

} // namespace ligt
