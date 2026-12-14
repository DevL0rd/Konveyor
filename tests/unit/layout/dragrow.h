#pragma once

#include "helpers.h"

namespace LayoutTest
{

inline const QString Primary = QStringLiteral("DP-1");

inline Config::Config narrowColumns()
{
    Config::Config config = instantConfig();
    config.layout.defaultColumnWidth = Config::PresetSize(Config::Fixed {400});
    return config;
}

inline void holdWindowDrag(Fixture &fixture, Layout::WindowId id, QPointF to)
{
    QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
    fixture.engine().updateWindowDrag(to, Primary);
    fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
    fixture.settle();
}

inline void dropWindowDrag(Fixture &fixture, Layout::WindowId id, QPointF to)
{
    holdWindowDrag(fixture, id, to);
    fixture.engine().endWindowDrag();
    fixture.settle();
}

inline bool sharesColumn(Fixture &fixture, Layout::WindowId a, Layout::WindowId b)
{
    return qFuzzyCompare(fixture.frame(a).left(), fixture.frame(b).left());
}

inline std::optional<QRectF> dropHint(Fixture &fixture)
{
    return fixture.engine().outputStates().constFirst().dropHint;
}

}
