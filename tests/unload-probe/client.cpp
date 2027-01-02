#include <QApplication>
#include <QWidget>
#include <QTouchEvent>
#include <QMouseEvent>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWindow>
#include <QPushButton>
#include <QDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QCloseEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QInputMethod>
#include <QPalette>
#include <QPainter>
#include <QPixmap>
#include <QtGui/qguiapplication_platform.h>
#include <xcb/xcb.h>
#include <QScreen>
#include <QShortcut>
#include <QThread>
#include <QTimer>
#include <LayerShellQt/Window>
#include <QtGui/qpa/qplatformwindow_p.h>
#include <QtWaylandClient/QWaylandClientExtension>
#include "qwayland-plasma-shell.h"
#include <KWaylandExtras>
#include <KWindowSystem>
#include <QFutureWatcher>
#include <QProcess>
// Counts the presses that reach it, a finger's and the pointer's.
class PressCounter : public QWidget {
public:
 PressCounter() { setAttribute(Qt::WA_AcceptTouchEvents); }
 int presses = 0;
protected:
 bool event(QEvent *e) override {
  if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick || e->type() == QEvent::TouchBegin) { ++presses; e->accept(); return true; }
  return QWidget::event(e);
 }
};
// Accepts text but never says where its cursor is, the way a terminal or a
// canvas-drawn editor can: the rectangle it reports is empty.
class BlindText : public QWidget {
public:
 QVariant inputMethodQuery(Qt::InputMethodQuery query) const override {
  if (query == Qt::ImCursorRectangle || query == Qt::ImAnchorRectangle) return QRect();
  if (query == Qt::ImEnabled) return true;
  return QWidget::inputMethodQuery(query);
 }
};
// A Qt terminal: its field is the whole window, its cursor stays on the line
// being typed on at the top, and nothing it says calls it a terminal.
class TerminalText : public QWidget {
public:
 QVariant inputMethodQuery(Qt::InputMethodQuery query) const override {
  if (query == Qt::ImCursorRectangle || query == Qt::ImAnchorRectangle) return QRect(10, 10, 1, 18);
  if (query == Qt::ImEnabled) return true;
  return QWidget::inputMethodQuery(query);
 }
};
// An editor holding a blank document, its cursor never told of: a tap on its
// text asks for the keys and moves nothing. The top of it is a toolbar, where
// a tap asks for nothing, or at its right end puts the text in a find field
// at the foot as the finger lifts and asks for the keys itself.
class BlankText : public QWidget {
public:
 BlankText() { find_ = new QLineEdit(this); }
 QVariant inputMethodQuery(Qt::InputMethodQuery query) const override {
  if (query == Qt::ImCursorRectangle || query == Qt::ImAnchorRectangle) return QRect(0, 0, 1, 16);
  if (query == Qt::ImEnabled) return true;
  return QWidget::inputMethodQuery(query);
 }
 void resizeEvent(QResizeEvent *) override { find_->setGeometry(10, height() - 40, width() - 20, 30); }
 void mousePressEvent(QMouseEvent *event) override {
  if (event->position().y() < 100) return;
  setFocus();
  QGuiApplication::inputMethod()->show();
 }
 void mouseReleaseEvent(QMouseEvent *event) override {
  if (event->position().y() >= 100 || event->position().x() < width() / 2) return;
  find_->setFocus();
  QGuiApplication::inputMethod()->show();
 }
private:
 QLineEdit *find_;
};
// A page that scrolls: only as the finger lifts is a tap no scroll, so then it
// takes the text and asks for the keys, its cursor on its first line.
class PageText : public QWidget {
public:
 PageText() { setAttribute(Qt::WA_InputMethodEnabled); setInputMethodHints(Qt::ImhMultiLine); }
 QVariant inputMethodQuery(Qt::InputMethodQuery query) const override {
  if (query == Qt::ImCursorRectangle || query == Qt::ImAnchorRectangle) return QRect(4, 4, 1, 16);
  if (query == Qt::ImEnabled) return true;
  return QWidget::inputMethodQuery(query);
 }
 void mousePressEvent(QMouseEvent *) override {}
 void mouseReleaseEvent(QMouseEvent *) override { setFocus(); QGuiApplication::inputMethod()->show(); }
};
// A stand-in for the Shuffle Bottom Surface on this private bus, speaking the
// interface the Keyboard asks it by: a dock band along the tablet's bottom edge
// that reserves its height, steps aside when the Keyboard asks for the region,
// says it has stopped reserving once that has gone out, and takes its room
// back when the Keyboard lets the region go. The Keyboard holds its keys below
// the screen's edge until the band has stopped reserving.
class BandStandIn : public QObject {
 Q_OBJECT
 Q_CLASSINFO("D-Bus Interface", "co.goodinput.BottomSurface")
public:
 explicit BandStandIn(int band) : m_band(band) {
  m_dock = new QWidget; m_dock->setObjectName("band");
  QPalette p = m_dock->palette(); p.setColor(QPalette::Window, QColor(0x10, 0x10, 0x10));
  m_dock->setPalette(p); m_dock->setAutoFillBackground(true);
  m_dock->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") m_dock->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(m_dock->windowHandle())) {
   layer->setScope(QStringLiteral("dock"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom
    | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
   layer->setExclusiveZone(band);
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  m_dock->resize(1280, band); m_dock->show();
 }
 // Only scriptable slots are exported to the bus.
public Q_SLOTS:
 // What the Keyboard reads: the band's height, where the dock sits on it, and
 // whether the band still holds its reservation.
 Q_SCRIPTABLE QString dockExtent(const QString &) const {
  return QString::fromUtf8(QJsonDocument(QJsonObject{
   {"schema", "co.goodinput.shuffle.dock-extent"}, {"version", 1}, {"output", "Virtual-0"},
   {"presenting", true}, {"reserving", m_reserving},
   {"band", QJsonObject{{"height", m_band}}},
   {"dock", QJsonObject{{"left", 440}, {"right", 840}, {"center", 640}}},
   {"available", QJsonObject{{"left", 440}, {"right", 440}}}}).toJson(QJsonDocument::Compact));
 }
 // The dock leaves first and the reservation goes after it, as the surface's
 // own presentation does.
 Q_SCRIPTABLE bool yieldRegion() {
  ++yields; m_yielded = true;
  QTimer::singleShot(120, this, [this] {
   if (!m_yielded) return;
   setZone(0);
   QTimer::singleShot(40, this, [this] { if (m_yielded) { m_reserving = false; Q_EMIT dockExtentChanged("Virtual-0"); } });
  });
  return true;
 }
 Q_SCRIPTABLE bool releaseRegion() {
  ++releases; m_yielded = false;
  setZone(m_band); m_reserving = true; Q_EMIT dockExtentChanged("Virtual-0");
  return true;
 }
public:
 QJsonObject state() const { return {{"reserving", m_reserving}, {"yielded", m_yielded}, {"yields", yields}, {"releases", releases}}; }
 int yields = 0, releases = 0;
Q_SIGNALS:
 Q_SCRIPTABLE void dockExtentChanged(const QString &outputName);
private:
 void setZone(int zone) {
  if (auto *layer = LayerShellQt::Window::get(m_dock->windowHandle())) { layer->setExclusiveZone(zone); m_dock->update(); }
 }
 QWidget *m_dock = nullptr;
 int m_band;
 bool m_reserving = true, m_yielded = false;
};
// A stand-in for Gooseberry on this private bus: one note stuck to one window,
// in its corner stack, moved when asked, and every ask kept for the scene.
class NotesStandIn : public QObject {
 Q_OBJECT
 Q_CLASSINFO("D-Bus Interface", "io.github.carlsonjm.Gooseberry.StuckNotes")
public:
 QString on;
 QStringList asked;
public Q_SLOTS:
 Q_SCRIPTABLE QVariantList Windows() const {
  if (on.isEmpty()) return {};
  const QVariantMap note{{"id", "note-1"}, {"title", "Milk"}, {"colourHex", "#f7d774"}};
  return {QVariantMap{{"windowIds", QStringList{on}}, {"caption", ""}, {"app", ""}, {"count", 1}, {"shown", true}, {"notes", QVariantList{note}}}};
 }
 Q_SCRIPTABLE void Pause(bool paused) { asked << (paused ? "pause" : "resume"); }
 Q_SCRIPTABLE void Show(const QString &window, const QString &, const QString &) { asked << "show " + bare(window); }
 Q_SCRIPTABLE void Write(const QString &note, const QString &window, const QString &, const QString &) { asked << "write " + note + " " + bare(window); }
 Q_SCRIPTABLE void StickTo(const QString &note, const QString &window, const QString &, const QString &) {
  asked << "stick " + note + " " + bare(window); on = bare(window); Q_EMIT WindowsChanged(Windows());
 }
Q_SIGNALS:
 Q_SCRIPTABLE void WindowsChanged(const QVariantList &windows);
private:
 static QString bare(QString id) { return id.remove('{').remove('}'); }
};
// Takes as long to draw as a browser laying a page out again, so each size the
// compositor asks for reaches the screen that much later.
class SlowPaint : public QWidget {
public:
 int delay = 0;
 void paintEvent(QPaintEvent *e) override { QThread::msleep(delay); QWidget::paintEvent(e); }
};
// Asks before it closes, as an editor holding unsaved work does: asked to
// close, it stays and puts its question in a box over itself.
class AsksFirst : public QWidget {
protected:
 void closeEvent(QCloseEvent *e) override {
  e->ignore();
  if (findChild<QMessageBox *>()) return;
  auto *box = new QMessageBox(QMessageBox::Question, "Unsaved probe", "Close without saving?",
                              QMessageBox::Yes | QMessageBox::No, this);
  box->setAttribute(Qt::WA_DeleteOnClose);
  box->open();
 }
};
// Asks before it closes from inside its own window, as a terminal with a
// running program does: no box of its own, only a question drawn over itself.
class AsksInside : public QWidget {
protected:
 void closeEvent(QCloseEvent *e) override {
  e->ignore();
  if (findChild<QLabel *>("question")) return;
  auto *question = new QLabel("Close without saving?", this);
  question->setObjectName("question");
  question->setAlignment(Qt::AlignCenter);
  question->setAutoFillBackground(true);
  question->setGeometry(rect().adjusted(60, 120, -60, -120));
  question->show();
 }
};
// Starts a move of the window it watches on that window's next press, as
// armMove does for the client's own.
class MovesOnPress : public QObject {
public:
 using QObject::QObject;
 bool eventFilter(QObject *watched, QEvent *e) override {
  if (e->type()!=QEvent::MouseButtonPress && e->type()!=QEvent::TouchBegin) return false;
  if (auto *w = qobject_cast<QWidget *>(watched); w && w->windowHandle()) w->windowHandle()->startSystemMove();
  watched->removeEventFilter(this);
  deleteLater();
  return false;
 }
};
// Keeps whole rows, as a terminal does: given a height, the window it watches
// takes the most whole rows that fit and stops short of the rest.
class KeepsRows : public QObject {
public:
 KeepsRows(QWidget *w, int row) : QObject(w), m_row(row) { setObjectName("rows"); w->installEventFilter(this); }
 bool eventFilter(QObject *watched, QEvent *e) override {
  if (e->type()!=QEvent::Resize) return false;
  auto *w = static_cast<QWidget *>(watched);
  QTimer::singleShot(0, this, [w, row = m_row] {
   const int whole = w->height() - w->height() % row;
   if (whole > 0 && whole != w->height()) w->resize(w->width(), whole);
  });
  return false;
 }
private:
 int m_row;
};
// A client that opens at the size it remembers whatever it is asked, as a
// browser does, then takes every size.
class Remembers : public QObject {
public:
 Remembers(QWidget *w, int answers) : QObject(w), m_size(w->size()), m_left(answers) { w->installEventFilter(this); }
 bool eventFilter(QObject *watched, QEvent *e) override {
  auto *w = static_cast<QWidget *>(watched);
  if (e->type()!=QEvent::Resize || m_left <= 0 || w->size()==m_size || !w->isVisible()) return false;
  --m_left;
  w->resize(m_size);
  return false;
 }
private:
 QSize m_size;
 int m_left;
};
class Bordered : public QWidget {
public:
 Bordered(int outside, int inside) : m_outside(outside), m_inside(inside) { setAttribute(Qt::WA_AcceptTouchEvents); setAttribute(Qt::WA_TranslucentBackground); setWindowFlag(Qt::FramelessWindowHint); }
 bool event(QEvent *e) override {
  if (e->type() == QEvent::TouchBegin) {
   const double y = static_cast<QTouchEvent *>(e)->points().first().position().y();
   if (y >= height() - m_outside - m_inside) windowHandle()->startSystemResize(Qt::BottomEdge);
   e->accept(); return true;
  }
  return QWidget::event(e);
 }
 void paintEvent(QPaintEvent *) override { QPainter(this).fillRect(rect().adjusted(m_outside, m_outside, -m_outside, -m_outside), QColor(0x33, 0x55, 0x77)); }
private:
 int m_outside, m_inside;
};
class Client : public QWidget {
 Q_OBJECT
public:
 Client() { setAttribute(Qt::WA_AcceptTouchEvents); if (qEnvironmentVariableIsSet("KADUNCE_TEST_FRAMELESS")) setWindowFlag(Qt::FramelessWindowHint); resize(900,650); }
 bool event(QEvent *e) override {
  if (resizeArmed && (e->type()==QEvent::TouchBegin || e->type()==QEvent::MouseButtonPress)) {
   resizeArmed = false;
   if (windowHandle()) windowHandle()->startSystemResize(Qt::BottomEdge);
  }
  if (moveArmed && (e->type()==QEvent::TouchBegin || e->type()==QEvent::MouseButtonPress)) {
   moveArmed = false;
   if (e->type()==QEvent::TouchBegin && qGuiApp->platformName()=="xcb") x11Request(8,1);
   else if (windowHandle()) windowHandle()->startSystemMove();
   // Some X11 applications, such as Steam, ask for the same move again on
   // one press, after the compositor has already begun the first.
   if (e->type()==QEvent::MouseButtonPress && qGuiApp->platformName()=="xcb"
       && qEnvironmentVariableIsSet("KADUNCE_TEST_REPEAT_MOVE"))
    QTimer::singleShot(30, this, [this] { x11Request(8,1); });
  }
  if(e->type()==QEvent::TouchBegin) { ++downs; e->accept(); return true; }
  if(e->type()==QEvent::TouchEnd) { ++ups; e->accept(); return true; }
  if(e->type()==QEvent::TouchCancel) { ++cancels; e->accept(); return true; }
  if(e->type()==QEvent::TouchUpdate) { e->accept(); return true; }
  if(e->type()==QEvent::MouseButtonPress || e->type()==QEvent::MouseButtonDblClick) ++presses;
  if(e->type()==QEvent::MouseButtonRelease) ++releases;
  return QWidget::event(e);
 }
public Q_SLOTS:
 void closeWindow() { QApplication::closeAllWindows(); }
 // Takes its own window away and stays on the bus, for a desktop with nothing open.
 void hideMain() { QApplication::setQuitOnLastWindowClosed(false); hide(); }
 void armMove() { moveArmed = true; }
 void armMoveOf(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle() == title) { w->installEventFilter(new MovesOnPress(w)); return; }
 }
 void armResize() { resizeArmed = true; }
 void minimumSizeHint(int width, int height) { setMinimumSize(width, height); }
 // Private test client only: exercise rejected EWMH requests through the real server.
 void x11Request(int direction, int button) {
  auto *native = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
  if (!native) return;
  auto *c = native->connection();
  const char name[] = "_NET_WM_MOVERESIZE";
  auto *atom = xcb_intern_atom_reply(c, xcb_intern_atom(c, false, sizeof(name)-1, name), nullptr);
  if (!atom) return;
  xcb_client_message_event_t e{}; e.response_type=XCB_CLIENT_MESSAGE; e.format=32;
  e.window=winId(); e.type=atom->atom; free(atom);
  const auto pos = QCursor::pos();
  e.data.data32[0]=pos.x(); e.data.data32[1]=pos.y(); e.data.data32[2]=direction; e.data.data32[3]=button; e.data.data32[4]=1;
  xcb_send_event(c, false, xcb_setup_roots_iterator(xcb_get_setup(c)).data->root,
   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY, reinterpret_cast<const char *>(&e));
  xcb_flush(c);
 }
 void companion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->resize(500,400); w->show(); }
 // A named window with a minimum size, so a scene can decide how many fit a
 // layout without depending on the layout's own pane count.
 void titledCompanion(const QString &title, int width, int height) { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); w->setMinimumSize(width, height); w->resize(width, height); w->show(); }
 // Opens at that size and answers so many other sizes with it before it takes one.
 void rememberingCompanion(const QString &title, int width, int height, int answers) {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); w->setMinimumSize(200, 120); w->resize(width, height);
  new Remembers(w, answers); w->show();
 }
 // A window of another application, by its desktop file id.
 void appCompanion(const QString &app, const QString &title, int width, int height) {
  const QString own = QGuiApplication::desktopFileName(); QGuiApplication::setDesktopFileName(app);
  titledCompanion(title, width, height); QGuiApplication::setDesktopFileName(own);
 }
 void largeCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Large admission probe"); w->setMinimumSize(1000,700); w->resize(1000,700); w->show(); }
 // Fits the 0.62 pane of a two-pane landscape layout on a 1280x800 output and
 // nothing smaller, so it can only be admitted by growing the layout and can
 // only land in the larger pane.
 void paneCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Pane admission probe"); w->setMinimumSize(700,600); w->resize(700,600); w->show(); }
 void widerCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Large admission probe"); w->setMinimumSize(1250,700); w->resize(1250,700); w->show(); }
 void immediateCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Immediate ownership probe"); w->setMinimumSize(1500,900); w->resize(1500,900); w->show(); }
 // A window in a named colour, so a photograph says which one is drawn.
 // A window of 2 px black and white stripes, so a photograph says whether
 // what is drawn over it blurs it.
 void stripedCompanion(const QString &title, int width, int height) {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title);
  QPixmap stripes(4, 4); stripes.fill(Qt::white);
  { QPainter painter(&stripes); painter.fillRect(0, 0, 2, 4, Qt::black); }
  QPalette p = w->palette(); p.setBrush(QPalette::Window, QBrush(stripes)); w->setPalette(p); w->setAutoFillBackground(true);
  w->resize(width, height); w->show();
 }
 void colouredCompanion(const QString &title, const QString &hex, int width, int height) { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); tint(w, QColor(QLatin1Char('#') + hex)); w->resize(width, height); w->show(); }
 // A window that maximizes itself a moment after it is shown, as an
 // application restoring its saved state does at sign-in.
 void lateMaximizedCompanion(const QString &title, const QString &hex, int delayMs) { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); tint(w, QColor(QLatin1Char('#') + hex)); w->resize(560, 420); w->show(); QTimer::singleShot(delayMs, w, [w] { w->showMaximized(); }); }
 void crossCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Cross ownership probe"); tint(w, QColor(0x2e, 0x8b, 0x57)); w->resize(400,300); w->show(); }
 // An app that draws its own frame: an unseen border of `outside` px around
 // it, and the last `inside` px of it, ask for a resize when touched.
 void borderedCompanion(const QString &title, int width, int height, int outside, int inside) {
  auto *w = new Bordered(outside, inside); w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title);
  w->setMinimumSize(300, 200); w->resize(width, height); w->winId();
  if (auto *wayland = w->windowHandle()->nativeInterface<QNativeInterface::Private::QWaylandWindow>()) wayland->setCustomMargins({outside, outside, outside, outside});
  w->show();
 }
 // A person closes the window of that name.
 void closeTitled(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle() == title) { w->close(); return; }
 }
 // A client whose own minimum grows while its layout is not live, the way one
 // does on a font or scale change. The rect its session stored is then a size
 // the client will not take, and the compositor clamps the placement to what
 // it will. Zero puts the minimum back.
 void companionMinimumSize(const QString &title, int width, int height) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) w->setMinimumSize(width, height);
 }
 // A client that keeps whole rows of the height given, as a terminal does, so
 // it stops short of the size it is given. Zero takes every size again.
 void companionRows(const QString &title, int row) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) {
    delete w->findChild<QObject *>("rows", Qt::FindDirectChildrenOnly);
    if (row > 0) new KeepsRows(w, row);
   }
 }
 // A window whose only text field sits at its bottom edge, focused, so the
 // text cursor it reports is where a keyboard raised from below arrives first.
 void textCompanion() {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard reveal probe");
  // One colour nothing else in the session uses, so a photograph can tell
  // this window's pixels from everything around it.
  QPalette colour = w->palette(); colour.setColor(QPalette::Window, QColor(0x2a, 0x6f, 0x97));
  w->setPalette(colour); w->setAutoFillBackground(true);
  auto *layout = new QVBoxLayout(w); layout->addStretch(); auto *field = new QLineEdit; field->setObjectName("revealField");
  layout->addWidget(field); w->resize(560,420); w->show(); w->activateWindow(); field->setFocus();
 }
 // The same, drawn slowly.
 void slowTextCompanion(int delay) {
  auto *w = new SlowPaint; w->delay = delay; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard slow probe");
  QPalette colour = w->palette(); colour.setColor(QPalette::Window, QColor(0x2a, 0x6f, 0x97));
  w->setPalette(colour); w->setAutoFillBackground(true);
  auto *layout = new QVBoxLayout(w); layout->addStretch(); auto *field = new QLineEdit;
  layout->addWidget(field); w->resize(560,420); w->show(); w->activateWindow(); field->setFocus();
 }
 // The same field halfway down, where a card's middle lands: a search box
 // centred on a page, or the line an editor's cursor is on.
 void centreTextCompanion() {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard centre probe");
  auto *layout = new QVBoxLayout(w); auto *field = new QLineEdit; field->setObjectName("centreField");
  layout->addStretch(); layout->addWidget(field); layout->addStretch();
  w->resize(560,420); w->show(); w->activateWindow(); field->setFocus();
 }
 // The same field at the top edge, where a raised keyboard never reaches.
 void topTextCompanion() {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard top probe");
  auto *layout = new QVBoxLayout(w); auto *field = new QLineEdit; layout->addWidget(field); layout->addStretch();
  w->resize(560,420); w->show(); w->activateWindow(); field->setFocus();
 }
 // Two fields, one at the top edge and one at the bottom, and the application
 // focuses the top one itself, as a browser focuses its address bar.
 void pairTextCompanion() {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard pair probe");
  auto *layout = new QVBoxLayout(w); auto *top = new QLineEdit; top->setObjectName("topField");
  auto *bottom = new QLineEdit; bottom->setObjectName("bottomField");
  layout->addWidget(top); layout->addStretch(); layout->addWidget(bottom);
  w->resize(560,420); w->show(); w->activateWindow(); top->setFocus();
 }
 // Where a named field's middle is in its window, as "x y" in the window's
 // own coordinates; a scene adds where the window stands.
 QString fieldCentre(const QString &title, const QString &name) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title))
    if (auto *field = w->findChild<QLineEdit *>(name)) {
     const QPoint c = field->mapTo(w, field->rect().center());
     return QStringLiteral("%1 %2").arg(c.x()).arg(c.y());
    }
  return {};
 }
 // Which field of this client has the focus, by name: what a touch landed in.
 QString focusedField() {
  QWidget *w = QApplication::focusWidget();
  return w ? w->window()->windowTitle() + QLatin1Char('/') + w->objectName() : QString();
 }
 // The Bottom Surface stand-in, registered as the surface registers itself:
 // the object first, then the name the Keyboard watches for.
 void bottomSurface(int band) {
  if (band_ || qGuiApp->platformName() != "wayland") return;
  band_ = new BandStandIn(band);
  QDBusConnection::sessionBus().registerObject("/BottomSurface", band_,
   QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
  QDBusConnection::sessionBus().registerService("co.goodinput.BottomSurface");
  // Said again once the name has had time to reach everyone watching for it.
  Q_EMIT band_->dockExtentChanged("Virtual-0");
  QTimer::singleShot(500, band_, [this] { Q_EMIT band_->dockExtentChanged("Virtual-0"); });
 }
 // One note stuck to a window, by Gooseberry's stand-in; then what it was asked.
 void stickNote(const QString &window) {
  if (!notes_) {
   notes_ = new NotesStandIn;
   QDBusConnection::sessionBus().registerObject("/StuckNotes", notes_,
    QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
  }
  notes_->on = window; notes_->asked.clear();
  if (!QDBusConnection::sessionBus().registerService("io.github.carlsonjm.gooseberry")) qWarning("no notes name");
  Q_EMIT notes_->WindowsChanged(notes_->Windows());
 }
 QString notesAsked() { return notes_ ? notes_->asked.join(", ") : QString(); }
 QString bandState() { return band_ ? QString::fromUtf8(QJsonDocument(band_->state()).toJson(QJsonDocument::Compact)) : QString("{}"); }
 // A window that asks for text input and reports no cursor at all.
 void blindTextCompanion() {
  auto *w = new BlindText; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard blind probe");
  w->setAttribute(Qt::WA_InputMethodEnabled); w->setFocusPolicy(Qt::StrongFocus); w->resize(560,420); w->show(); w->activateWindow(); w->setFocus();
 }
 // The window's application is the terminal a desktop file by this name
 // describes; the ones after it are the probe's own again.
void terminalTextCompanion(const QString &app) {
  const QString own = QGuiApplication::desktopFileName(); QGuiApplication::setDesktopFileName(app);
  auto *w = new TerminalText; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard terminal probe");
  w->setAttribute(Qt::WA_InputMethodEnabled); w->setFocusPolicy(Qt::StrongFocus); w->resize(560,420); w->show(); w->activateWindow(); w->setFocus();
  QGuiApplication::setDesktopFileName(own);
 }
 // An editor holding many lines, its cursor on the first.
void linesTextCompanion() {
  auto *w = new QPlainTextEdit; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard lines probe");
  w->setPlainText(QString("a line of text\n").repeated(60)); w->resize(560,420); w->show(); w->activateWindow(); w->setFocus();
 }
 // An editor holding two lines, empty below them.
 void shortTextCompanion() {
  auto *w = new QPlainTextEdit; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Keyboard short probe");
  w->setPlainText("a line of text\nand another"); w->resize(560,420); w->show(); w->activateWindow(); w->setFocus();
 }
 // A message: its address line holds the text, its body is empty below its
 // two lines, or a page that scrolls.
 void messageCompanion(bool scrolls) {
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(scrolls ? "Keyboard page probe" : "Keyboard message probe");
  auto *address = new QLineEdit; QWidget *body = scrolls ? static_cast<QWidget *>(new PageText) : new QPlainTextEdit("a line of text\nand another");
  auto *rows = new QVBoxLayout(w); rows->addWidget(address); rows->addWidget(body, 1);
  w->resize(560,420); w->show(); w->activateWindow(); address->setFocus();
 }
 // The window takes a size of its own accord, as a client answering a
 // configure the compositor has since superseded does.
 void resizeCompanion(const QString &title, int width, int height) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) w->resize(width, height);
 }
 void fullScreenCompanion(const QString &title, bool full) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) full ? w->showFullScreen() : w->showNormal();
 }
 void focusText(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) {
    // Focus leaves and returns so the client reports its cursor afresh; a
    // client reports it on a focus or cursor change, not on a resize.
    w->activateWindow(); QWidget *target = w->findChild<QLineEdit *>(); if (!target) target = w;
    target->clearFocus(); target->setFocus();
   }
 }
 // Typing ends: the field lets go of the text cursor and the window keeps
 // the focus, as a tap on the page around a field leaves it.
 void leaveText(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) {
    w->setFocusPolicy(Qt::StrongFocus); w->setFocus();
   }
 }
 // What a window's field holds.
 QString fieldText(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title))
    if (auto *field = w->findChild<QLineEdit *>()) return field->text();
  return {};
 }
 // The dialogs an application opens over itself: a save dialog and a
 // confirmation, both modal to this window, and a plain dialog that is not.
 void saveDialog() { auto *d = new QFileDialog(this, "Save probe"); d->setOption(QFileDialog::DontUseNativeDialog); d->setAcceptMode(QFileDialog::AcceptSave); d->setAttribute(Qt::WA_DeleteOnClose); d->open(); }
 void confirmDialog() { auto *d = new QMessageBox(QMessageBox::Question, "Confirm probe", "Discard changes?", QMessageBox::Yes | QMessageBox::No, this); d->setAttribute(Qt::WA_DeleteOnClose); d->open(); }
 void plainDialog() { auto *d = new QDialog(this); d->setWindowTitle("Dialog probe"); d->resize(420,300); d->setAttribute(Qt::WA_DeleteOnClose); d->show(); }
 // A plain dialog in its own colour, so a photograph finds where it is drawn,
 // and wider than the smaller pane of a Bento pair.
 void tintedDialog() { auto *d = new QDialog(this); d->setWindowTitle("Tinted dialog probe"); tint(d, QColor(0xc0, 0x3a, 0x8a)); d->resize(700,300); d->setAttribute(Qt::WA_DeleteOnClose); d->show(); }
 void closeDialogs() { for (auto *d : findChildren<QDialog *>()) d->close(); }
 // A window in a named colour that asks before it closes.
 void askingCompanion(const QString &title, const QString &hex) { auto *w = new AsksFirst; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); tint(w, QColor(QLatin1Char('#') + hex)); w->resize(560,420); w->show(); }
 // A window in a named colour that asks inside itself before it closes.
 void insideAskingCompanion(const QString &title, const QString &hex) { auto *w = new AsksInside; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); tint(w, QColor(QLatin1Char('#') + hex)); w->resize(560,420); w->show(); }
 // A tooltip over this window: a popup that no layout ever holds.
 void tooltip() { auto *w = new QWidget(this, Qt::ToolTip); w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("tooltip"); w->setGeometry(40,40,160,32); w->show(); }
 void closeTooltip() { for (auto *w : findChildren<QWidget *>("tooltip", Qt::FindDirectChildrenOnly)) w->close(); }
 // A press in the window of that title opens a window of another application,
 // a program of its own, with the ticket the compositor gives for the press.
 void opensOnPress(const QString &title, const QString &app, const QString &opened) {
  struct Opens : QObject {
   QString app, opened;
   Opens(QObject *parent, const QString &a, const QString &o) : QObject(parent), app(a), opened(o) {}
   bool eventFilter(QObject *on, QEvent *event) override {
    if (event->type() != QEvent::MouseButtonPress) return false;
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
     auto env = QProcessEnvironment::systemEnvironment();
     env.insert("XDG_ACTIVATION_TOKEN", watcher->result());
     auto *program = new QProcess(qApp); program->setProcessEnvironment(env); program->setProcessChannelMode(QProcess::ForwardedChannels);
     program->start(QCoreApplication::applicationFilePath(), {"--opened", app, opened});
     watcher->deleteLater(); deleteLater();
    });
    watcher->setFuture(KWaylandExtras::xdgActivationToken(static_cast<QWidget *>(on)->windowHandle(), app));
    return false;
   }
  };
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle() == title) w->installEventFilter(new Opens(w, app, opened));
 }
 // The icon a dock carries: a small window of a known title that Plasma's
 // shell calls a tooltip, as the dock's own is, taking no focus and no input.
 void carriedIcon(int x, int y, int side) {
  struct Shell : QWaylandClientExtensionTemplate<Shell>, QtWayland::org_kde_plasma_shell {
   Shell() : QWaylandClientExtensionTemplate(8) { initialize(); }
  };
  static Shell shell;
  auto *w = new QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
  w->setAttribute(Qt::WA_DeleteOnClose); w->setAttribute(Qt::WA_ShowWithoutActivating); w->setAttribute(Qt::WA_QuitOnClose, false);
  w->setObjectName("carriedIcon"); w->setWindowTitle("Shuffle carried icon"); tint(w, QColor(0xe0, 0x90, 0x20)); w->resize(side, side);
  w->winId(); w->windowHandle()->create();
  auto *on = w->windowHandle()->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
  const auto say = [=] {
   QtWayland::org_kde_plasma_surface placed(shell.get_surface(on->surface()));
   placed.set_role(QtWayland::org_kde_plasma_surface::role_tooltip); placed.set_position(x, y);
  };
  if (on && shell.isActive()) { if (on->surface()) say(); else connect(on, &QNativeInterface::Private::QWaylandWindow::surfaceCreated, w, say); }
  w->show();
 }
 void closeCarriedIcon() { for (auto *w : QApplication::topLevelWidgets()) if (w->objectName() == "carriedIcon") w->close(); }
 // A name on the session bus, as a program of the session holds one.
 bool ownName(const QString &name) { return QDBusConnection::sessionBus().registerService(name); }
 bool dropName(const QString &name) { return QDBusConnection::sessionBus().unregisterService(name); }
 void closeCompanion(const QString &title) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) w->close();
 }
 // Each in its own colour, so a photograph says which window is showing.
 static void tint(QWidget *w, QColor c) { QPalette p = w->palette(); p.setColor(QPalette::Window, c); w->setPalette(p); w->setAutoFillBackground(true); }
 // Plasma's desktop view on Wayland: a layer surface with the desktop scope,
 // under everything on the first output, where the tablet fixture holds cards.
 // Plasma's takes the keys when nothing else has them; this one if asked.
 void desktopSurface(bool takesKeys = false) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); tint(w, QColor(0x33, 0x44, 0x55));
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("desktop"));
   layer->setLayer(LayerShellQt::Window::LayerBackground);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
    | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
   layer->setExclusiveZone(-1);
   layer->setKeyboardInteractivity(takesKeys ? LayerShellQt::Window::KeyboardInteractivityOnDemand : LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->show();
 }
 // A bar over everything, clear of the edge, as the tour's stands above the
 // dock: in the layer system sheets use, and counting what is pressed on it.
 void overlayBar(int width, int height, int up) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new PressCounter; w->setObjectName("overlayBar"); w->setAttribute(Qt::WA_QuitOnClose, false); tint(w, QColor(0xff, 0xff, 0xff)); w->resize(width, height);
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("utility"));
   layer->setLayer(LayerShellQt::Window::LayerOverlay);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom));
   layer->setMargins(QMargins(0, 0, 0, up));
   layer->setExclusiveZone(-1);
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->show();
 }
 int overlayPresses() { for (auto *w : QApplication::topLevelWidgets()) if (w->objectName() == "overlayBar") return static_cast<PressCounter *>(w)->presses; return -1; }
 // A dock along the tablet's bottom edge that reserves its height, and gives
 // the reservation up and takes it back as a bottom surface does for the keys.
 // Raised off the edge, it leaves the desktop bare beneath it.
 void dockSurface(int height, int raised = 0) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("dock"); tint(w, QColor(0x10, 0x10, 0x10));
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("dock"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom
    | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
   layer->setExclusiveZone(height);
   layer->setMargins(QMargins(0, 0, 0, raised));
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->resize(1280, height); w->show();
 }
 // A status bar along the top edge of a named display, as a panel there is:
 // it covers the band a window is carried to for that edge.
 void topBarSurface(const QString &output, int height) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("topbar"); w->setWindowTitle("Top bar probe"); tint(w, QColor(0x10, 0x10, 0x10));
  w->winId();
  int width = 1280;
  for (QScreen *screen : qGuiApp->screens())
   if (screen->name() == output) { w->windowHandle()->setScreen(screen); width = screen->geometry().width(); }
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("dock"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop
    | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
   layer->setExclusiveZone(height);
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->resize(width, height); w->show();
 }
// A panel along one edge of a named display that counts its presses, by
// pointer or finger, so a scene can say whether they reach it.
 void panelSurface(const QString &output, const QString &edge, int size) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new PressCounter; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("panel " + output + " " + edge); w->setWindowTitle("Panel probe"); tint(w, QColor(0x10, 0x10, 0x10));
  w->winId();
  QRect area(0, 0, 1280, 800);
  for (QScreen *screen : qGuiApp->screens())
   if (screen->name() == output) { w->windowHandle()->setScreen(screen); area = screen->geometry(); }
  const bool across = edge == "top" || edge == "bottom";
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   using L = LayerShellQt::Window;
   layer->setScope(QStringLiteral("dock"));
   layer->setLayer(L::LayerTop);
   layer->setAnchors(across ? L::Anchors((edge == "top" ? L::AnchorTop : L::AnchorBottom) | L::AnchorLeft | L::AnchorRight)
    : L::Anchors((edge == "left" ? L::AnchorLeft : L::AnchorRight) | L::AnchorTop | L::AnchorBottom));
   layer->setExclusiveZone(size);
   layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
   layer->setScreenConfiguration(L::ScreenFromQWindow);
  }
  if (across) w->resize(area.width(), size); else w->resize(size, area.height());
  w->show();
 }
 int panelPresses(const QString &output, const QString &edge) {
  for (auto *w : QApplication::topLevelWidgets())
   if (auto *panel = dynamic_cast<PressCounter *>(w); panel && w->objectName() == "panel " + output + " " + edge) return panel->presses;
  return -1;
 }
 // A panel applet's popup, such as Status opens: a surface KWin keeps above
 // application windows, standing over the middle of the tablet.
 void popupSurface() {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("popup"); w->setWindowTitle("Popup probe"); tint(w, QColor(0x8a, 0x2b, 0xe2));
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("notification"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors());
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->resize(420, 300); w->show();
 }
 // A panel's popup that takes the keys while it is open, as the calendar
 // and the tray's do, at the top of a named display.
 void keyedPopup(const QString &display) {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("popup"); w->setWindowTitle("Keyed popup probe"); tint(w, QColor(0x8a, 0x2b, 0xe2));
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == display) w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("notification"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop));
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  QObject::connect(new QShortcut(QKeySequence(Qt::Key_Escape), w), &QShortcut::activated, w, &QWidget::close);
  w->resize(300, 200); w->show();
 }
 // A popup band across the whole display's middle, over whatever card
 // stands there, as a panel applet's popup stands over a card.
 void popupBand() {
  if (qGuiApp->platformName() != "wayland") return;
  auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setObjectName("popup"); w->setWindowTitle("Popup band probe"); tint(w, QColor(0x8a, 0x2b, 0xe2));
  w->winId();
  for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
  if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
   layer->setScope(QStringLiteral("notification"));
   layer->setLayer(LayerShellQt::Window::LayerTop);
   layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
   layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
   layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
  }
  w->resize(1280, 120); w->show();
 }
 void closePopup() {
  for (auto *w : QApplication::topLevelWidgets()) if (w->objectName() == "popup") w->close();
 }
 void dockReserve(int zone) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->objectName() == "dock")
    if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) { layer->setExclusiveZone(zone); w->update(); }
 }
 // A window that keeps its own size, as a fixed dialog-like app does.
 void fixedCompanion(const QString &title, const QString &hex, int width, int height) { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title); tint(w, QColor(QLatin1Char('#') + hex)); w->setFixedSize(width, height); w->show(); }
 // A client that draws the nearest size of its own to the one it is given,
 // as a terminal keeps whole rows and columns.
 void steppedCompanion(const QString &title, const QString &hex, int step) {
  struct Stepped : QWidget {
   int step = 1;
   void resizeEvent(QResizeEvent *event) override {
    QWidget::resizeEvent(event);
    const QSize whole(width() - width() % step, height() - height() % step);
    if (whole != size()) QTimer::singleShot(0, this, [this, whole] { resize(whole); });
   }
  };
  auto *w = new Stepped; w->step = std::max(1, step); w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle(title);
  tint(w, QColor(QLatin1Char('#') + hex)); w->resize(500, 400); w->show();
 }
 void ordinaryCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Ordinary neighbor probe"); tint(w, QColor(0xc8, 0x8a, 0x1e)); w->resize(560,420); w->show(); }
 void oversizedCompanion() { auto *w = new QWidget; w->setAttribute(Qt::WA_DeleteOnClose); w->setWindowTitle("Oversized ownership probe"); w->setMinimumSize(1500,900); w->resize(1500,900); w->show(); }
 // A client that changes its own frame, the way a terminal does on a font or
 // scale change. The window it names is a pane whose layout is not live, so
 // nothing is holding the frame and the request lands.
 void resizeCompanion(const QString &title, int delta) {
  for (auto *w : QApplication::topLevelWidgets())
   if (w->isWindow() && w->windowTitle().contains(title)) w->resize(w->width(), w->height() + delta);
 }
 void clickTarget() {
  auto *button = new QPushButton("Unload safety target");
  button->setAttribute(Qt::WA_DeleteOnClose);
  button->setGeometry(1400,200,500,400);
  connect(button, &QPushButton::pressed, this, [this] { ++targetPresses; });
  connect(button, &QPushButton::released, this, [this] { ++targetReleases; });
  connect(button, &QPushButton::clicked, this, [this] { ++targetClicks; });
  button->show();
 }
 QString targetState() { return QString::fromUtf8(QJsonDocument(QJsonObject{{"press",targetPresses},{"release",targetReleases},{"click",targetClicks}}).toJson(QJsonDocument::Compact)); }
 QString state() { return QString::fromUtf8(QJsonDocument(QJsonObject{{"touchDown",downs},{"touchUp",ups},{"cancel",cancels},{"press",presses},{"release",releases}}).toJson(QJsonDocument::Compact)); }
 void reset() { downs=ups=cancels=presses=releases=0; }
private: BandStandIn *band_ = nullptr; NotesStandIn *notes_ = nullptr;
 bool moveArmed = false, resizeArmed = false; int downs=0,ups=0,cancels=0,presses=0,releases=0;
 int targetPresses=0,targetReleases=0,targetClicks=0;
};
// With --surface TITLE, a clear layer surface over the tablet's work area
// and nothing else, as Shuffle Settings and the keyboard sheet are.
static int surfaceOnly(const QString &title, bool frost) {
 auto *w = new QWidget; w->setWindowTitle(title); w->setAttribute(Qt::WA_TranslucentBackground);
 w->winId();
 for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
 if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
  layer->setScope(QStringLiteral("shuffle-settings"));
  layer->setLayer(LayerShellQt::Window::LayerTop);
  layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
   | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
  layer->setExclusiveZone(0);
  layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
  layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
 }
 w->show();
 // As Shuffle Settings does when it shows; the keyboard sheet never asks.
 if (frost) QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
  "org.kde.KWin", "/Kadunce", "co.goodinput.Kadunce", "frostBehind") << true);
 return qApp->exec();
}
// A panel's fade laid under the windows, as the Context Panel lays its tail.
static int fadeOnly() {
 auto *w = new QWidget; w->setAttribute(Qt::WA_TranslucentBackground);
 w->setFixedHeight(40);
 w->winId();
 for (QScreen *screen : qGuiApp->screens()) if (screen->name() == "Virtual-0") w->windowHandle()->setScreen(screen);
 if (auto *layer = LayerShellQt::Window::get(w->windowHandle())) {
  layer->setScope(QStringLiteral("on-screen-display"));
  layer->setLayer(LayerShellQt::Window::LayerBottom);
  layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop
   | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
  layer->setExclusiveZone(-1);
  layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
  layer->setScreenConfiguration(LayerShellQt::Window::ScreenFromQWindow);
 }
 w->show();
 return qApp->exec();
}
// A program another opens: one window, of the application and title named.
static int openedOnly(const QString &app, const QString &title, const QString &ticket) {
 QGuiApplication::setDesktopFileName(app);
 auto *w = new QWidget; w->setWindowTitle(title); w->setMinimumSize(240, 160); w->resize(240, 160); w->show();
 // One that shows its ticket only once it is up.
 if (!ticket.isEmpty()) QTimer::singleShot(500, w, [w, ticket] { KWindowSystem::setCurrentXdgActivationToken(ticket); KWindowSystem::activateWindow(w->windowHandle()); });
 return qApp->exec();
}
// The blank document as an application just started shows it. Qt places a cursor
// it was never told of by the field that last held the text in the process.
int blankOnly() {
 BlankText w; w.setWindowTitle("Keyboard blank probe");
 w.setAttribute(Qt::WA_InputMethodEnabled); w.setFocusPolicy(Qt::StrongFocus); w.resize(560,420); w.show(); w.activateWindow(); w.setFocus();
 return QApplication::exec();
}
int main(int argc,char**argv) {
 // Kept from Qt, which would show it as the window opens.
 QString late;
 if (argc > 3 && QByteArray(argv[2]).endsWith(".late")) { late = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); qunsetenv("XDG_ACTIVATION_TOKEN"); }
 QApplication a(argc,argv); if (argc > 3 && QByteArray(argv[1]) == "--opened") return openedOnly(QString::fromUtf8(argv[2]), QString::fromUtf8(argv[3]), late); if (argc > 1 && QByteArray(argv[1]) == "--fade") return fadeOnly(); if (argc > 1 && QByteArray(argv[1]) == "--blank") return blankOnly(); if (argc > 2 && QByteArray(argv[1]) == "--surface") return surfaceOnly(QString::fromUtf8(argv[2]), argc > 3 && QByteArray(argv[3]) == "--frost"); Client w; w.showMaximized(); QDBusConnection::sessionBus().registerService("co.goodinput.UnloadClient"); QDBusConnection::sessionBus().registerObject("/Client",&w,QDBusConnection::ExportAllSlots); return a.exec(); }
#include "client.moc"
