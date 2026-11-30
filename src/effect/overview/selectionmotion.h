#pragma once

#include "anim/animation.h"
#include "anim/clock.h"
#include "config/types.h"
#include "layout/engine/engine.h"

#include <QHash>
#include <QList>
#include <QRectF>
#include <QString>

#include <optional>

namespace Konveyor
{

struct ShownRing
{
    QString output;
    QRectF canvas;
    Config::CornerRadius radius;
    double lift = 0;
};

class SelectionMotion final
{
public:
    SelectionMotion();
    SelectionMotion(const SelectionMotion &) = delete;
    SelectionMotion &operator=(const SelectionMotion &) = delete;

    void configure(const Config::Animations &animations, bool lifts, bool glide);
    void setStill(bool still);
    void setTime(Anim::Duration now);
    void select(std::optional<Layout::WindowId> selected);
    void reset();
    void settle();

    double lift(Layout::WindowId id) const;
    QList<Layout::WindowId> lifted() const;
    bool lifting(Layout::WindowId id) const;
    std::optional<double> glide() const;
    const std::optional<ShownRing> &glideFrom() const { return m_from; }
    void ringShown(const std::optional<ShownRing> &ring) { m_shown = ring; }
    bool moving() const;

private:
    struct Spring
    {
        std::optional<Anim::Animation> motion;
        double target = 0;
        double value() const { return motion ? motion->value() : target; }
        bool running() const { return motion && !motion->isFinished(); }
    };

    Spring springTo(const Spring &from, double target, bool animated) const;
    bool instant() const;

    Anim::Duration m_now {};
    Anim::Clock m_clock;
    Config::AnimationParams m_params;
    bool m_liftsAnimated = true;
    bool m_glideEnabled = true;
    bool m_still = false;
    std::optional<Layout::WindowId> m_selected;
    QHash<Layout::WindowId, Spring> m_lifts;
    std::optional<Spring> m_glide;
    std::optional<ShownRing> m_from;
    std::optional<ShownRing> m_shown;
};

}
