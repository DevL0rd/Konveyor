#pragma once

#include "helpers.h"
#include "zoomrecorder.h"

#include "layout/gestures/gesturerouter.h"

using namespace LayoutTest;

namespace
{

const QString Output = QStringLiteral("DP-1");

struct Rig
{
    explicit Rig(const Config::Config &config = wideColumns())
        : fixture(config)
        , router(fixture.engine())
    {
        router.setConfig(config.gestures);
        router.setZoomSink(&zoom);
    }

    Layout::WindowId threeColumnsFocusedFirst()
    {
        fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        fixture.add(QStringLiteral("c"));
        fixture.perform(QStringLiteral("focus-column-first"));
        return *fixture.focused();
    }

    void threeFingerTouch(QPointF start, qint64 time = 0)
    {
        for (qint32 id = 0; id < 3; ++id) {
            router.touchDown(id, start + QPointF(id * 40.0, 0.0), time, Output, Layout::TouchScope::All);
        }
    }

    void moveTouches(QPointF delta, qint64 time, int count = 3)
    {
        for (qint32 id = 0; id < count; ++id) {
            positions[id] += delta;
            router.touchMotion(id, QPointF(100.0 + id * 40.0, 500.0) + positions[id], time);
        }
    }

    void fourFingerTouchSwipe(QPointF origin, QPointF delta, int steps)
    {
        for (qint32 id = 0; id < 4; ++id) {
            router.touchDown(id, origin + QPointF((id - 1.5) * 40.0, 0.0), 0, Output, Layout::TouchScope::All);
        }
        for (int step = 1; step <= steps; ++step) {
            for (qint32 id = 0; id < 4; ++id) {
                router.touchMotion(id, origin + QPointF((id - 1.5) * 40.0, 0.0) + delta * step / steps, step * 16);
            }
        }
        for (qint32 id = 0; id < 4; ++id) {
            router.touchUp(id, 1000);
        }
        fixture.settle();
    }

    QList<QPointF> fourFingersDown()
    {
        const QList<QPointF> start {QPointF(400, 400), QPointF(600, 400), QPointF(400, 600), QPointF(600, 600)};
        for (qint32 id = 0; id < 4; ++id) {
            router.touchDown(id, start[id], 0, Output, Layout::TouchScope::All);
        }
        return start;
    }

    std::pair<Layout::WindowId, Layout::WindowId> twoRowColumn()
    {
        const Layout::WindowId top = fixture.add(QStringLiteral("a"));
        const Layout::WindowId bottom = fixture.add(QStringLiteral("b"));
        fixture.perform(QStringLiteral("consume-or-expel-window-left"));
        fixture.settle();
        return {top, bottom};
    }

    ZoomRecorder zoom;
    Fixture fixture;
    Layout::GestureRouter router;
    QHash<qint32, QPointF> positions;
};

}
