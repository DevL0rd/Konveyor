#include "overview/overviewsystem.h"

#include "config/log.h"
#include "overview/canvasrenderer.h"
#include "overview/magnifierbridge.h"
#include "overview/minimap.h"
#include "overview/overviewinput.h"
#include "overview/transitions.h"
#include "overview/zoomcontroller.h"
#include "overview/zoomtrace.h"

#include <effect/effecthandler.h>

#include <QMetaMethod>
#include <QMetaObject>

#include <utility>

namespace Konveyor
{

namespace
{

QLatin1StringView requestName(Layout::OverviewRequest request)
{
    switch (request) {
    case Layout::OverviewRequest::Open:
        return QLatin1StringView("open");
    case Layout::OverviewRequest::Close:
        return QLatin1StringView("close");
    case Layout::OverviewRequest::Toggle:
        return QLatin1StringView("toggle");
    }
    Q_UNREACHABLE();
}

bool kdeZoomUsable()
{
    const KWin::Effect *zoom = KWin::effects->findEffect(QStringLiteral("zoom"));
    if (!zoom) {
        return false;
    }
    const QMetaObject *meta = zoom->metaObject();
    return hasMethodNamed(meta, "zoomTo") && meta->indexOfProperty("targetZoom") >= 0;
}

}

OverviewSystem::OverviewSystem(OverviewHost host)
    : m_host(std::move(host))
    , m_magnifier(std::make_unique<ZoomController>(m_host))
    , m_renderer(std::make_unique<CanvasRenderer>(m_host, m_magnifier->model()))
    , m_input(std::make_unique<OverviewInteraction>(m_host, m_magnifier->model(),
          OverviewControls {
              [this](
                  const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window) { m_magnifier->zoomInto(target, window); },
              [this] { m_magnifier->closeToReturn(); },
              [this](const QString &output, const QPointF &delta) { m_magnifier->pan(output, delta); },
              [this] { m_magnifier->releasePan(); },
              [this](const QString &output, const QPointF &camera) { m_magnifier->follow(output, camera); },
              [this](int direction, const Layout::ZoomFocus &focus) { m_magnifier->zoomStep(direction, focus); },
          }))
    , m_minimap(std::make_unique<StackMinimap>(m_host, *m_magnifier))
    , m_transitions(std::make_unique<WorkspaceTransitions>(m_host, *m_renderer))
{
    m_magnifier->setSelectionSink([this](Layout::WindowId id) { m_input->select(id); });
}

OverviewSystem::~OverviewSystem() = default;

bool OverviewSystem::isActive() const
{
    return m_renderer->isActive() || m_minimap->isActive() || m_transitions->isActive() || m_magnifier->isActive();
}

bool OverviewSystem::isShown() const
{
    return m_magnifier->overviewShown();
}

void OverviewSystem::prePaintScreen(KWin::ScreenPrePaintData &data)
{
    m_zoomTime += m_clock.tick(data.view);
    m_magnifier->prePaintScreen(data, m_zoomTime);
    m_input->prePaintScreen();
    m_renderer->setSelection(m_input->selection());
    m_renderer->setReorder(m_input->reorder());
    m_renderer->setHints(m_input->hints());
    m_renderer->prePaintScreen(data, m_zoomTime);
    m_minimap->prePaintScreen(data, m_zoomTime);
    m_lastWindow = nullptr;
    if (m_renderer->isActive() || m_minimap->isActive()) {
        data.mask = static_cast<int>(static_cast<unsigned>(data.mask) | KWin::Effect::PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS);
    }
}

void OverviewSystem::postPaintScreen()
{
    m_magnifier->postPaintScreen();
    m_minimap->postPaintScreen();
    m_renderer->postPaintScreen();
}

void OverviewSystem::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data)
{
    m_lastWindow = window;
    m_renderer->prePaintWindow(view, window, data);
}

bool OverviewSystem::placeWindow(WindowPaint &paint)
{
    const VisibilityHolds *rendered = m_renderer->holds();
    if (m_minimap->holdsForCopies(paint.window) && !(rendered && rendered->isHeld(paint.window))) {
        return false;
    }
    return m_renderer->placeWindow(paint);
}

void OverviewSystem::beginScreen(const KWin::Region &deviceRegion)
{
    m_overlayRegion = deviceRegion;
    m_overlayPainted = false;
}

void OverviewSystem::windowPainted(KWin::EffectWindow *window, const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport)
{
    m_renderer->windowPainted(window, OverlayTarget {renderTarget, viewport, m_overlayRegion});
    if (window == m_lastWindow) {
        paintOverlay(renderTarget, viewport);
    }
}

void OverviewSystem::endScreen(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport)
{
    paintOverlay(renderTarget, viewport);
}

void OverviewSystem::paintOverlay(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport)
{
    if (std::exchange(m_overlayPainted, true)) {
        return;
    }
    const OverlayTarget target {renderTarget, viewport, m_overlayRegion};
    m_renderer->paintOverlay(target);
    m_minimap->paintOverlay(target);
}

void OverviewSystem::flushed()
{
    m_input->flushed();
    m_transitions->flushed();
    m_magnifier->flushed();
}

void OverviewSystem::configChanged(const Config::Config &config)
{
    m_renderer->configChanged(config);
    m_input->configChanged(config);
    m_minimap->configChanged(config);
    m_magnifier->configChanged(config);
    m_reduceMotion = config.animations.reduceMotion || !config.animations.enabled;
    applyHoldStill();
}

void OverviewSystem::setOnBattery(bool onBattery)
{
    m_onBattery = onBattery;
    applyHoldStill();
}

void OverviewSystem::applyHoldStill()
{
    const bool still = m_reduceMotion || m_onBattery;
    if (still == std::exchange(m_still, still)) {
        return;
    }
    m_renderer->holdStill(still);
}

void OverviewSystem::windowRemoved(Layout::WindowId id)
{
    m_input->windowRemoved(id);
}

void OverviewSystem::outputRemoved(const QString &name)
{
    m_input->outputRemoved(name);
    m_minimap->outputRemoved(name);
    m_magnifier->outputRemoved(name);
}

void OverviewSystem::screenLocked(bool locked)
{
    m_renderer->screenLocked(locked);
    m_input->screenLocked(locked);
    m_minimap->screenLocked(locked);
    m_magnifier->screenLocked(locked);
}

void OverviewSystem::teardown(bool compositorQuitting)
{
    m_renderer->teardown(compositorQuitting);
    m_input->teardown(compositorQuitting);
    m_minimap->teardown(compositorQuitting);
    m_transitions->teardown(compositorQuitting);
    m_magnifier->teardown(compositorQuitting);
}

void OverviewSystem::requestOverview(Layout::OverviewRequest request)
{
    qCInfo(lcKonveyor) << "konveyor: overview request" << requestName(request);
    m_magnifier->requestOverview(request);
}

bool OverviewSystem::borderActivated(KWin::ElectricBorder border)
{
    return m_magnifier->borderActivated(border);
}

bool OverviewSystem::key(KWin::KeyboardKeyEvent *event)
{
    return m_input->key(event);
}

bool OverviewSystem::pinchBegin(int fingers)
{
    Q_UNUSED(fingers)
    return false;
}

bool OverviewSystem::pinchUpdate(double scale)
{
    Q_UNUSED(scale)
    return false;
}

bool OverviewSystem::pinchEnd()
{
    return false;
}

bool OverviewSystem::swipeBegin(int fingers)
{
    if (m_magnifier->swipeBegin(fingers)) {
        return true;
    }
    m_swipeSwallowed = isShown();
    return m_swipeSwallowed;
}

bool OverviewSystem::swipeUpdate(const QPointF &delta, qint64 timestampMs)
{
    return m_magnifier->swipeUpdate(delta, timestampMs) || m_swipeSwallowed;
}

bool OverviewSystem::swipeEnd()
{
    return m_magnifier->swipeEnd() || std::exchange(m_swipeSwallowed, false);
}

bool OverviewSystem::axis(const KWin::PointerAxisEvent *event)
{
    return m_magnifier->axis(event) || m_input->axis(*event);
}

bool OverviewSystem::touchDown(qint32 id, const QPointF &position, qint64 timestampMs)
{
    return m_input->touchDown(id, position, timestampMs);
}

bool OverviewSystem::touchMotion(qint32 id, const QPointF &position, qint64 timestampMs)
{
    return m_input->touchMotion(id, position, timestampMs);
}

bool OverviewSystem::touchUp(qint32 id, qint64 timestampMs)
{
    return m_input->touchUp(id, timestampMs);
}

void OverviewSystem::touchCancel()
{
    m_input->touchCancel();
}

QJsonDocument OverviewSystem::status() const
{
    QJsonObject hints;
    const std::optional<OverviewHints> shown = m_input->hints();
    if (shown) {
        for (auto entry = shown->windows.cbegin(); entry != shown->windows.cend(); ++entry) {
            hints.insert(QString::number(entry.key()), entry.value());
        }
    }
    return QJsonDocument(QJsonObject {
        {QStringLiteral("hints_shown"), shown.has_value()},
        {QStringLiteral("hints"), hints},
        {QStringLiteral("enabled"), m_host.config().overview.enabled},
        {QStringLiteral("kde_zoom"), kdeZoomUsable()},
        {QStringLiteral("kde_overview"), KWin::effects->findEffect(QStringLiteral("overview")) != nullptr},
        {QStringLiteral("opengl"), KWin::effects->isOpenGLCompositing()},
    });
}

QJsonDocument OverviewSystem::zoomTrace() const
{
    QJsonObject trace = m_renderer->trace().object();
    trace.insert(QStringLiteral("zoom_paused"), m_magnifier->paused());
    return QJsonDocument(trace);
}

QString OverviewSystem::debugAction(const QJsonObject &action)
{
    const QString name = action.value(QStringLiteral("debug")).toString();
    const QJsonValue on = action.value(QStringLiteral("on"));
    if (name == QLatin1String("zoom-trace")) {
        if (!on.isBool()) {
            return QStringLiteral("zoom-trace needs a boolean \"on\"");
        }
        return m_renderer->setTrace(on.toBool());
    }
    if (name == QLatin1String("zoom-pause")) {
        const QJsonValue after = action.value(QStringLiteral("after"));
        if (!after.isUndefined()) {
            if (!after.isDouble() || after.toDouble() < 0.0 || !on.isUndefined()) {
                return QStringLiteral(
                    "zoom-pause \"after\" takes a number of seconds of zoom time after the next overview request, without \"on\"");
            }
            return m_magnifier->pauseAfter(Anim::durationFromSeconds(after.toDouble()));
        }
        if (!on.isBool() && !on.isUndefined()) {
            return QStringLiteral("zoom-pause takes an optional boolean \"on\", where leaving it out pauses");
        }
        return m_magnifier->setPaused(on.toBool(true));
    }
    return QStringLiteral("unknown debug action \"%1\"").arg(name);
}

CpuSpan::CpuSpan(OverviewSystem &overview)
    : m_overview(overview.tracing() ? &overview : nullptr)
    , m_start(m_overview ? threadCpuTime() : std::chrono::nanoseconds {})
{ }

void CpuSpan::end()
{
    if (m_overview) {
        m_overview->addFrameCpu(threadCpuTime() - m_start);
        m_overview = nullptr;
    }
}

}
