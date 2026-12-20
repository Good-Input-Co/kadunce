/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

// A display whose Board switch is on places its windows by the Board
// (BoardLayout.h) and shows them through its camera (BoardCamera.h). The
// windows stay panes of this stage's session on that display: the Board says
// where each goes, and owns none of them.
#include "DesktopStageInternal.h"

#include "BoardStage.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <virtualdesktops.h>

#include <QJsonDocument>

namespace Kadunce
{
namespace
{
QString boardAppOf(const KWin::EffectWindow *window)
{
    const QString desktopFile = window->window() ? window->window()->desktopFileName() : QString();
    return desktopFile.isEmpty() ? window->windowClass() : desktopFile;
}

QRectF boardRect(const KWin::Rect &rect)
{
    return QRectF(rect.x(), rect.y(), rect.width(), rect.height());
}

// Beyond the right edge of every display, far enough that no pointer, edge or
// neighbouring display reaches it.
QRectF parkedFrame(QSizeF size, double top)
{
    double right = 0.0;
    for (const KWin::LogicalOutput *output : KWin::effects->screens())
        if (output) right = std::max(right, double(output->geometry().x() + output->geometry().width()));
    return QRectF(QPointF(right + 4000.0, top), size);
}

bool isRightmost(const KWin::LogicalOutput *output)
{
    const double edge = output->geometry().x() + output->geometry().width();
    for (const KWin::LogicalOutput *other : KWin::effects->screens())
        if (other && other != output && other->geometry().x() + other->geometry().width() > edge) return false;
    return true;
}

QString savedKey(const QString &key)
{
    const KWin::VirtualDesktop *desktop = KWin::effects->currentDesktop();
    return key + QLatin1Char('@') + (desktop ? desktop->id() : QString());
}

const char *stepName(BoardStep step)
{
    switch (step) {
    case BoardStep::In: return "in";
    case BoardStep::Out: return "out";
    case BoardStep::Back: return "back";
    case BoardStep::Alone: return "alone";
    }
    return "?";
}
}

bool DesktopStageController::isBoardSession(const Session &session) const
{
    return m_boards.contains(session.outputName);
}

Board::WindowId DesktopStageController::boardId(KWin::EffectWindow *window)
{
    auto found = m_boardIds.constFind(window);
    if (found != m_boardIds.cend()) return *found;
    const Board::WindowId id = m_nextBoardWindow++;
    m_boardIds.insert(window, id);
    return id;
}

DesktopStageController::BoardOnDisplay &DesktopStageController::openBoard(const QString &key)
{
    auto found = m_boards.find(key);
    if (found != m_boards.end()) return *found;
    BoardOnDisplay board;
    const KConfigGroup saved = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("BoardSaved"));
    const QByteArray text = saved.readEntry(savedKey(key), QByteArray());
    if (!text.isEmpty()) {
        board.layout.restore(QJsonDocument::fromJson(text).object());
        qInfo() << "Kadunce" << Revision << "Board on" << key << "restored with"
                << board.layout.waitingPlaces().size() << "places waiting for their windows";
    }
    return *m_boards.insert(key, board);
}

void DesktopStageController::saveBoard(const QString &key) const
{
    const auto board = m_boards.constFind(key);
    if (board == m_boards.cend()) return;
    if (const BoardStage *stage = m_host->boardStage(); stage && stage->sessionEnding()) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "is not saved while the session may be ending";
        return;
    }
    KConfigGroup saved = KSharedConfig::openConfig(QStringLiteral("kaduncerc"))->group(QStringLiteral("BoardSaved"));
    saved.writeEntry(savedKey(key), QJsonDocument(board->layout.save()).toJson(QJsonDocument::Compact));
    saved.sync();
}

bool DesktopStageController::boardAdmits(KWin::EffectWindow *window)
{
    BoardStage *stage = m_host->boardStage();
    KWin::LogicalOutput *output = window ? window->screen() : nullptr;
    if (!stage || !output || !stage->isOn(output)) return false;
    const QString key = outputKey(output);
    if (!m_boards.contains(key) && m_sessions.contains(key)) {
        // A Bento layout already here gives its windows back first.
        restoreSession(key);
    }
    (void)openBoard(key);
    Session &session = m_sessions[key];
    session.outputName = key;
    for (const auto &saved : std::as_const(session.snapshots))
        if (saved.window == window) return true;
    session.snapshots.append(makeSnapshot(window));
    qInfo() << "Kadunce" << Revision << "Board on" << key << "takes" << logNameOf(window);
    (void)applyBoard(session, true, window);
    return true;
}

bool DesktopStageController::boardRemoved(const QString &key, KWin::EffectWindow *window)
{
    auto board = m_boards.find(key);
    if (board == m_boards.end()) return false;
    const Board::WindowId id = m_boardIds.take(window);
    if (id != Board::NoWindow) {
        board->layout.remove(id);
        board->windows.remove(id);
    }
    if (BoardStage *stage = m_host->boardStage()) stage->forget(window);
    qInfo() << "Kadunce" << Revision << "Board on" << key << "gives back the place of" << logNameOf(window);
    saveBoard(key);
    auto session = m_sessions.find(key);
    if (session == m_sessions.end()) return true;
    if (session->snapshots.isEmpty()) {
        m_sessions.erase(session);
        return true;
    }
    (void)applyBoard(session.value(), false, nullptr);
    return true;
}

bool DesktopStageController::boardMinimizedChanged(KWin::EffectWindow *window)
{
    if (!window || !window->window()) return false;
    const QString key = outputKey(window->screen());
    auto session = m_sessions.find(key);
    const bool held = session != m_sessions.end() && session->windows.contains(window);
    if (!window->isMinimized()) {
        if (held || ownsWindow(window)) return false;
        return boardAdmits(window);
    }
    if (!held || !isBoardSession(*session) || session->applying) return false;
    qInfo() << "Kadunce" << Revision << "Board on" << key << ":" << logNameOf(window)
            << "was minimized, so its place is given back";
    removeWindow(window, false);
    return true;
}

bool DesktopStageController::boardKeeps(Session &session, const char *path)
{
    // The Board keeps its own places; the windows it shows are those the
    // session holds awake.
    session.windows.clear();
    for (const auto &saved : std::as_const(session.snapshots))
        if (saved.window && !saved.userMinimized && !saved.parked) session.windows.append(saved.window);
    session.rects.resize(std::size_t(session.windows.size()));
    if (!m_boardLogged.contains(QString::fromLatin1(path))) {
        m_boardLogged.insert(QString::fromLatin1(path));
        qInfo() << "Kadunce" << Revision << "Board on" << session.outputName << "keeps its places:" << path
                << "does not lay out a Board display";
    }
    return true;
}

bool DesktopStageController::boardHoldsRailAt(QPointF position)
{
    for (auto it = m_boards.cbegin(); it != m_boards.cend(); ++it) {
        const KWin::LogicalOutput *output = outputForKey(it.key());
        if (!output || !boardRect(output->geometry()).contains(position)) continue;
        qInfo() << "Kadunce" << Revision << "Board on" << it.key() << "has no dividers to hold";
        return true;
    }
    return false;
}

bool DesktopStageController::applyBoard(Session &session, bool activate, KWin::EffectWindow *focus, bool geometryNow)
{
    const QString key = session.outputName;
    auto board = m_boards.find(key);
    QPointer<KWin::LogicalOutput> output = outputForKey(key);
    BoardStage *stage = m_host->boardStage();
    if (board == m_boards.end() || !output || !stage) return false;
    const QRectF area = boardRect(stageArea(output));
    board->layout.setArea(area);
    (void)boardKeeps(session, "applySession");
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    // Windows the session holds that the Board has no place for arrive, the
    // place of the window in use split for them; places whose windows left go.
    for (const auto &window : std::as_const(session.windows)) {
        const Board::WindowId id = boardId(window);
        if (board->layout.contains(id)) continue;
        const QSizeF minimum = window->window() ? QSizeF(window->window()->minSize()) : QSizeF();
        const Board::WindowId inUse = active && active != window ? m_boardIds.value(active, Board::NoWindow) : Board::NoWindow;
        const qsizetype waiting = board->layout.waitingPlaces().size();
        const Board::NodeId place = board->layout.add(
            Board::Arrival{id, minimum, boardAppOf(window), window->caption()}, inUse, board->camera.view().framed);
        board->windows.insert(id, window);
        const bool reclaimed = board->layout.waitingPlaces().size() < waiting;
        if (reclaimed || !board->opened.isValid()) board->opened.start();
        qInfo() << "Kadunce" << Revision << "Board on" << key << (reclaimed ? "gives back its saved place to" : "places")
                << logNameOf(window) << "at" << board->layout.rectOf(place) << "minimum" << minimum;
    }
    for (const Board::WindowId id : board->layout.windows()) {
        const auto window = board->windows.value(id);
        if (window && session.windows.contains(window)) continue;
        board->layout.remove(id);
        board->windows.remove(id);
    }
    if (!board->layout.waitingPlaces().isEmpty() && board->opened.isValid() && board->opened.elapsed() > 20000) {
        qInfo() << "Kadunce" << Revision << "Board on" << key << "lets go of"
                << board->layout.waitingPlaces().size() << "places whose windows did not come back";
        board->layout.forgetWaiting();
    }
    if (geometryNow) saveBoard(key);
    const QRectF display = boardRect(output->geometry());
    const bool canPark = isRightmost(output);
    QList<BoardDrawn> drawn;
    session.rects.assign(std::size_t(session.windows.size()), BentoRect{});
    QList<QPointer<KWin::EffectWindow>> live;
    QPointer<KWin::EffectWindow> firstLive;
    for (const Board::Shown &shown : board->camera.shown(board->layout)) {
        const QPointer<KWin::EffectWindow> window = board->windows.value(shown.window);
        if (!window || window->isDeleted() || !window->window()) continue;
        BoardDrawn next;
        next.window = window;
        next.tier = shown.tier;
        // A window only partly in view is a picture: its frame stays on its
        // own display, and only the part in view is drawn.
        if (next.tier == Board::Tier::Live && !display.contains(shown.screen.adjusted(1, 1, -1, -1)))
            next.tier = Board::Tier::Picture;
        next.screen = shown.screen;
        QSizeF size(std::floor(shown.size.width()), std::floor(shown.size.height()));
        if (next.tier != Board::Tier::Live && (size.width() > display.width() || size.height() > display.height())) {
            // A frame larger than the display keeps its place's shape at the
            // display's size, and never less than its minimum.
            const double fit = std::min(display.width() / size.width(), display.height() / size.height());
            size = QSizeF(std::floor(size.width() * fit), std::floor(size.height() * fit))
                       .expandedTo(window->window()->minSize());
        }
        if (next.tier == Board::Tier::Parked) {
            if (!canPark)
                qWarning() << "Kadunce" << Revision << "Board on" << key
                           << "is not the rightmost display, so a parked window would fall onto another";
            // A parked window keeps the size it has; it is resized when it
            // comes back into view.
            const QSizeF kept = QRectF(window->frameGeometry()).size();
            next.frame = parkedFrame(kept.isEmpty() ? size : kept, area.top());
            next.screen = QRectF(next.frame.topLeft(), size);
        } else if (next.tier == Board::Tier::Live) {
            next.frame = QRectF(QPointF(std::round(shown.screen.x()), std::round(shown.screen.y())), size);
            live.append(window);
            if (!firstLive) firstLive = window;
        } else {
            // Kept at its usable size at its place's corner, within the display.
            QPointF at(std::round(shown.screen.x()), std::round(shown.screen.y()));
            at.setX(std::max(display.left(), std::min(at.x(), display.right() - size.width())));
            at.setY(std::max(display.top(), std::min(at.y(), display.bottom() - size.height())));
            next.frame = QRectF(at, size);
            qInfo() << "Kadunce" << Revision << "Board on" << key << "shows" << logNameOf(window)
                    << (next.tier == Board::Tier::Icon ? "as its icon" : "as a picture") << "in" << shown.screen
                    << "minimum" << window->window()->minSize() << "scale"
                    << (size.width() > 0.0 ? shown.screen.width() / size.width() : 0.0);
        }
        const int index = session.windows.indexOf(window);
        if (index >= 0 && area.width() > 0.0 && area.height() > 0.0)
            session.rects[std::size_t(index)] = BentoRect{(next.frame.x() - area.x()) / area.width(),
                (next.frame.y() - area.y()) / area.height(), next.frame.width() / area.width(),
                next.frame.height() / area.height()};
        drawn.append(next);
    }
    stage->show(key, drawn, !geometryNow);
    session.applying = true;
    const auto done = qScopeGuard([&] {
        auto current = m_sessions.find(key);
        if (current != m_sessions.end()) current->applying = false;
    });
    for (const BoardDrawn &next : std::as_const(drawn)) {
        const QPointer<KWin::EffectWindow> window = next.window;
        if (!window || window->isDeleted() || !window->window()) continue;
        const QRectF frame(window->frameGeometry());
        if (frame == next.frame) continue;
        // While the camera travels, only a window coming out of its park is
        // moved; the rest are moved once it stops.
        const bool wasParked = frame.left() >= display.right() + 1000.0;
        if (!geometryNow && !(wasParked && next.tier != Board::Tier::Parked)) continue;
        QPointer<KWin::Window> client = window->window();
        const auto valid = [&] {
            return window && !window->isDeleted() && client && window->window() == client && output
                && !window->isUserMove() && !window->isUserResize();
        };
        if (next.tier == Board::Tier::Parked) {
            // Moved only: KWin brings a window it resizes off every display
            // back into view once the client draws the new size.
            if (valid()) client->moveResize(KWin::RectF(next.frame));
            continue;
        }
        if (!applyNativePlacement(client.data(), output.data(), KWin::RectF(next.frame), valid)) continue;
    }
    // Live windows stand over pictures and icons, which are larger than they look.
    if (live.size() != drawn.size())
        for (const auto &window : std::as_const(live))
            if (window && window->window()) KWin::workspace()->raiseWindow(window->window());
    const bool activeParked = active && stage->parked(active);
    KWin::EffectWindow *wanted = activate && focus && live.contains(focus) ? focus
        : activeParked ? firstLive.data() : nullptr;
    if (wanted && wanted->window()) {
        KWin::workspace()->raiseWindow(wanted->window());
        focusShownWindow(wanted->window());
    }
    return true;
}

bool DesktopStageController::boardStep(BoardStep step, QPointF at)
{
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    QString key;
    for (auto it = m_boards.cbegin(); it != m_boards.cend(); ++it) {
        const KWin::LogicalOutput *output = outputForKey(it.key());
        if (output && boardRect(output->geometry()).contains(at)) key = it.key();
    }
    if (active && m_boardIds.contains(active))
        for (auto it = m_boards.cbegin(); it != m_boards.cend(); ++it)
            if (it->windows.contains(m_boardIds.value(active))) key = it.key();
    auto board = m_boards.find(key);
    auto session = m_sessions.find(key);
    if (board == m_boards.end() || session == m_sessions.end()) return false;
    const Board::WindowId inUse = active ? m_boardIds.value(active, Board::NoWindow) : Board::NoWindow;
    bool moved = false;
    QPointF toward = at;
    switch (step) {
    case BoardStep::In:
        for (const Board::Shown &shown : board->camera.shown(board->layout))
            if (shown.window == inUse && shown.tier != Board::Tier::Parked) toward = shown.screen.center();
        moved = board->camera.zoomIn(board->layout, toward);
        break;
    case BoardStep::Out: moved = board->camera.zoomOut(board->layout); break;
    case BoardStep::Back: moved = board->camera.back(board->layout); break;
    case BoardStep::Alone:
        if (inUse == Board::NoWindow || !board->layout.contains(inUse)) break;
        if (board->camera.view().alone == inUse) board->camera.frame(board->layout.placeOf(inUse));
        else board->camera.frameAlone(inUse);
        moved = true;
        break;
    }
    const Board::View view = board->camera.view();
    qInfo() << "Kadunce" << Revision << "Board on" << key << "step" << stepName(step)
            << (moved ? "frames" : "stays at") << "node" << view.framed << board->layout.rectOf(view.framed)
            << "alone" << view.alone << "toward" << toward << "in use" << inUse;
    if (moved) (void)applyBoard(session.value(), false, nullptr, false);
    return moved;
}

void DesktopStageController::boardSettle(const QString &outputName)
{
    auto session = m_sessions.find(outputName);
    if (session == m_sessions.end() || !isBoardSession(*session)) return;
    (void)applyBoard(session.value(), false, nullptr, true);
}

void DesktopStageController::boardSwitched(const QString &outputName, bool on)
{
    KWin::LogicalOutput *output = outputForKey(outputName);
    if (on) {
        // Windows already on the display keep their owner; the Board takes
        // the windows that open there from now on.
        if (!output) return;
        if (m_sessions.contains(outputName) && !m_boards.contains(outputName)) restoreSession(outputName);
        (void)openBoard(outputName);
        qInfo() << "Kadunce" << Revision << "Board on" << outputName << "leaves"
                << collectWindows(output, nullptr).size() << "windows already there as they are";
        return;
    }
    auto board = m_boards.find(outputName);
    if (board == m_boards.end()) return;
    BoardStage *stage = m_host->boardStage();
    for (const auto &window : std::as_const(board->windows)) {
        if (stage && window) stage->forget(window);
        m_boardIds.remove(window);
    }
    m_boards.erase(board);
    if (m_sessions.contains(outputName)) restoreSession(outputName);
}
}
