#pragma once

#include <QPointF>

#include <optional>

namespace KWin
{
struct PointerAxisEvent;
}

namespace Konveyor
{

struct ZoomAxis
{
    enum class Kind
    {
        Notch,
        ScrollBegin,
        Scroll,
        ScrollEnd
    };

    Kind kind = Kind::Notch;
    double amount = 0;
    QPointF position;
};

class ZoomFilter
{
public:
    std::optional<ZoomAxis> decode(const KWin::PointerAxisEvent &event);
    void reset();
    bool isScrolling() const { return m_scrolling; }

private:
    bool m_scrolling = false;
};

}
