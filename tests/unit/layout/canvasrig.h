#pragma once

#include "layout/overview/canvas.h"

#include <QPointF>
#include <QRectF>
#include <QString>

namespace CanvasRig
{

using namespace Konveyor::Layout;

inline constexpr double Gap = 16;

inline StackWindow window(WindowId id, QRectF frame, bool floating = false, bool sticky = false)
{
    return {id, frame, floating, sticky};
}

inline WorkspaceStack makeStack(const QString &output = QStringLiteral("DP-1"), QPointF origin = QPointF(), int rows = 3, int active = 2)
{
    WorkspaceStack stack;
    stack.output = output;
    stack.geometry = QRectF(origin, QSizeF(1920, 1080));
    stack.workArea = QRectF(origin, QSizeF(1920, 1040));
    stack.tileArea = QRectF(Gap, Gap, 1920 - 2 * Gap, 1040 - 2 * Gap);
    stack.gap = Gap;
    stack.activeIndex = active;
    stack.position = active - 1;
    for (int row = 0; row < rows; ++row) {
        StackWorkspace workspace;
        workspace.id = static_cast<WorkspaceId>(row + 10);
        workspace.index = row + 1;
        workspace.isActive = row == active - 1;
        const WindowId base = static_cast<WindowId>(100 * (row + 1));
        if (row == 0) {
            workspace.windows.append(window(base + 1, stack.tileArea));
        } else if (row == active - 1) {
            const double width = (stack.tileArea.width() - Gap) / 2.0;
            workspace.windows.append(window(base + 1, QRectF(Gap, Gap, width, stack.tileArea.height())));
            workspace.windows.append(window(base + 2, QRectF(Gap + width + Gap, Gap, width, stack.tileArea.height())));
            workspace.windows.append(window(base + 3, QRectF(Gap + 2 * (width + Gap), Gap, width, stack.tileArea.height())));
            workspace.windows.append(window(base + 4, QRectF(600, 300, 500, 400), true));
        }
        workspace.isEmpty = workspace.windows.isEmpty();
        stack.workspaces.append(workspace);
    }
    return stack;
}

inline WorkspaceStack makeWide(const QString &output = QStringLiteral("DP-1"), QPointF origin = QPointF())
{
    WorkspaceStack stack = makeStack(output, origin);
    stack.workspaces[1].windows.append(window(299, QRectF(9000, Gap, 900, stack.tileArea.height())));
    return stack;
}

}
