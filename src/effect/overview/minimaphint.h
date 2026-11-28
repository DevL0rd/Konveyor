#pragma once

#include "config/types.h"

#include <QColor>
#include <QSizeF>
#include <QString>

#include <map>
#include <memory>

namespace KWin
{
class GLTexture;
}

namespace Konveyor
{

QString minimapHintText(const Config::Config &config);

struct MinimapHintLook
{
    QString text;
    QColor foreground;
    QColor background;
    bool operator==(const MinimapHintLook &) const = default;
};

class MinimapHint final
{
public:
    MinimapHint();
    ~MinimapHint();
    MinimapHint(const MinimapHint &) = delete;
    MinimapHint &operator=(const MinimapHint &) = delete;

    void setLook(const MinimapHintLook &look);
    QSizeF size() const { return m_size; }
    KWin::GLTexture *texture(double scale);
    void release();

private:
    MinimapHintLook m_look;
    QSizeF m_size;
    std::map<double, std::unique_ptr<KWin::GLTexture>> m_textures;
};

}
