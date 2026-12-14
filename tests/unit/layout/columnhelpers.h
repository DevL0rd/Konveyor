#pragma once

#include "helpers.h"

namespace LayoutTest
{

inline QList<Layout::WindowId> addColumns(Fixture &fixture, int count)
{
    QList<Layout::WindowId> ids;
    for (int i = 0; i < count; ++i) {
        ids.append(fixture.add(QStringLiteral("column")));
    }
    return ids;
}

}
