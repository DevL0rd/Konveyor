#pragma once

#include <QColor>
#include <QSizeF>
#include <QString>

#include <functional>
#include <map>
#include <memory>

class QPainter;

namespace KWin
{
class GLTexture;
}

namespace Konveyor
{

struct LabelLook
{
    QString text;
    QString shortcut;
    QColor ink;
    double k = 1;
    bool operator==(const LabelLook &) const = default;
};

struct BadgeLook
{
    QString code;
    QColor edge;
    double k = 1;
};

class OverlayArt final
{
public:
    OverlayArt();
    ~OverlayArt();
    OverlayArt(const OverlayArt &) = delete;
    OverlayArt &operator=(const OverlayArt &) = delete;

    static double artScale(double zoom);
    static QSizeF labelSize(const LabelLook &look);
    static QSizeF badgeSize(const BadgeLook &look);

    KWin::GLTexture *line(const QColor &color);
    KWin::GLTexture *label(const LabelLook &look, double scale);
    KWin::GLTexture *badge(const BadgeLook &look, double scale);
    void release();

private:
    KWin::GLTexture *cached(const QString &key, const QSize &pixels, double scale, const std::function<void(QPainter &)> &paint);

    std::map<QString, std::unique_ptr<KWin::GLTexture>> m_textures;
};

}
