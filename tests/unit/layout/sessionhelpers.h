#pragma once

#include "helpers.h"

#include "layout/engine/savedlayout.h"

namespace LayoutTest
{

inline constexpr qint64 StartupMs = 60000;

inline Layout::SavedLayout throughJson(const Layout::SavedLayout &layout)
{
    return Layout::savedLayoutFromJson(Layout::savedLayoutToJson(layout));
}

struct Session
{
    Fixture fixture;
    QHash<QString, Layout::WindowId> windows;

    explicit Session(const Layout::SavedLayout &layout, const Config::Config &config = instantConfig())
        : fixture(config)
    {
        Layout::LayoutSession::restore(fixture.engine(), throughJson(layout));
    }

    Layout::WindowId open(const Layout::WindowProperties &properties, const QString &name)
    {
        const Layout::WindowId id = 100 + static_cast<Layout::WindowId>(windows.size());
        if (!Layout::LayoutSession::addWindow(fixture.engine(), id, properties, QString())) {
            fixture.engine().addWindow(id, properties, QString(), Layout::ActivationPolicy::Smart);
        }
        fixture.settle();
        windows.insert(name, id);
        return id;
    }

    Layout::WindowId open(const QString &app) { return open(makeWindow(app, app), app); }

    void retitle(const QString &name, const QString &app, const QString &title)
    {
        fixture.engine().updateWindowProperties(windows.value(name), makeWindow(app, title));
        fixture.settle();
    }

    QString where(const QString &name)
    {
        const Layout::WindowState state = fixture.state(windows.value(name));
        return QStringLiteral("%1:%2:%3").arg(state.workspaceIndex).arg(state.columnIndex).arg(state.tileIndex);
    }

    QStringList openAndLocate(const QStringList &order)
    {
        for (const QString &app : order) {
            open(app);
        }
        QStringList places;
        for (const QString &app : order) {
            places.append(app + QLatin1Char(' ') + where(app));
        }
        places.sort();
        return places;
    }
};

inline void moveToWorkspace(Fixture &fixture, Layout::WindowId window, const QString &workspace)
{
    fixture.engine().perform(action(QStringLiteral("move-window-to-workspace"), {workspace}), window);
    fixture.settle();
}

inline Layout::SavedLayout twoBrowserWindows()
{
    Fixture before;
    before.addWith(makeWindow(QStringLiteral("browser"), QStringLiteral("Mail")));
    const auto news = before.addWith(makeWindow(QStringLiteral("browser"), QStringLiteral("News")));
    moveToWorkspace(before, news, QStringLiteral("2"));
    return Layout::LayoutSession::capture(before.engine());
}

inline Layout::SavedLayout onTwoWorkspaces()
{
    Fixture before;
    before.add(QStringLiteral("a"));
    moveToWorkspace(before, before.add(QStringLiteral("b")), QStringLiteral("2"));
    return Layout::LayoutSession::capture(before.engine());
}

inline Layout::SavedLayout savedOf(Fixture &fixture)
{
    return Layout::LayoutSession::capture(fixture.engine());
}

inline bool restoring(Session &session)
{
    return Layout::LayoutSession::isRestoring(session.fixture.engine());
}

inline bool restores(Fixture &fixture, Layout::WindowId id, const Layout::WindowProperties &properties, const QString &output = {})
{
    return Layout::LayoutSession::addWindow(fixture.engine(), id, properties, output);
}

}
