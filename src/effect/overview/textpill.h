#pragma once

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

QSizeF textPillSize(const QString &text);

struct TextPillLook
{
    QString text;
    QColor foreground;
    QColor background;
    bool operator==(const TextPillLook &) const = default;
};

class TextPill final
{
public:
    TextPill();
    ~TextPill();
    TextPill(const TextPill &) = delete;
    TextPill &operator=(const TextPill &) = delete;

    void setLook(const TextPillLook &look);
    QSizeF size() const { return m_size; }
    KWin::GLTexture *texture(double scale);
    void release();

private:
    TextPillLook m_look;
    QSizeF m_size;
    std::map<double, std::unique_ptr<KWin::GLTexture>> m_textures;
};

}
