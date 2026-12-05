/***********************************************************************/
/*                                                                     */
/*       This file is part of the Grasp software package               */
/*                                                                     */
/*  Copyright (c) 2019-present, Jocelyn SEROT (jocelyn.serot@uca.fr)   */
/*                       All rights reserved.                          */
/*                                                                     */
/*    This source code is licensed under the license found in the      */
/*      LICENSE file in the root directory of this source tree.        */
/*                                                                     */
/***********************************************************************/

#include "misc.h"
#include "globals.h"
#include "model.h"
#include "diagram.h"
#include "transition.h"
#include "stateProperties.h"
#include "compiler.h"
#include "transitionProperties.h"
#include "include/nlohmann_json.h"
#include <QMessageBox>
#include <QInputDialog>
#include <QDir>
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneWheelEvent>
#include <QKeyEvent>
#include <QNativeGestureEvent>
#include <QScrollBar>
#include <QImage>
#include <QPainter>
#include <QPdfWriter>
#include <QPageSize>
#include <QFileInfo>
#include <cmath>
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include <QGuiApplication>
#include <QTimer>
#include <map>
#include <memory>
#include <vector>

#define QEVENT_LEAVE QEvent::GraphicsSceneLeave
#define SKIP_EMPTY_PARTS Qt::SkipEmptyParts

QString Diagram::statePrefix = "S";
QColor Diagram::lineColor = Qt::lightGray;
QColor Diagram::boxColor = Qt::black;

const int Diagram::canvas_width = 500;
const int Diagram::canvas_height = 1000;

Diagram::Diagram(
  Model *model,
  QString name,
  QList<Iov*> vars,
  QList<State*> states,
  QList<Transition*> transitions)
  : QGraphicsScene(nullptr)
{
  this->name = name;
  this->model = model;
  this->view = new QGraphicsView(this);
  view->setFocusPolicy(Qt::StrongFocus); // For the keyboard shortcuts (see keyPressEvent)
  view->viewport()->installEventFilter(this); // For the pinch gestures (see eventFilter)
  foreach ( Iov* var, vars) {
    qDebug () << "Creating diagram: adding var" << var->name << toString(var->type);
      this->vars.append(var);
      }
    foreach ( State *state, states ) {
      qDebug () << "Creating diagram: adding state" << state->getId() << "[" << state << "]";
      addState(state);
      }
    foreach ( Transition *transition, transitions ) {
      qDebug () << "Creating diagram: adding transition" << transition->getSrcState()->getId() << " -> " << transition->getDstState()->getId();
      addTransition(transition);
      transition->updatePosition();
      }
    updateSceneRect();
    Q_ASSERT(Globals::mainWindow);
    connect(this, SIGNAL(modelModified()), Globals::mainWindow, SLOT(modelModified()));
    connect(this, SIGNAL(mouseEnter()), Globals::mainWindow, SLOT(updateCursor()));
    connect(this, SIGNAL(mouseLeave()), Globals::mainWindow, SLOT(resetCursor()));
    connect(this, SIGNAL(propertiesRequested()), Globals::mainWindow, SLOT(showDiagramProperties()));
    connect(this, SIGNAL(contextMenuRequested(QPoint)), Globals::mainWindow, SLOT(showDiagramContextMenu(QPoint)));
    connect(this, SIGNAL(selectModeRequested()), Globals::mainWindow, SLOT(selectMode()));
    qDebug() << "Diagram::ctor: this=" << this << "view=" << view;
}

Diagram::Diagram(Model *model, QString name)
  : Diagram(model, name, QList<Iov*>(), QList<State*>(), QList<Transition*>())
{
}

Diagram *Diagram::duplicate()
{
    // Note: QGraphicsItems have no copy constructors...
    qDebug() << "Duplicating diagram" << name;
    QMap<State*,State*> copied_states;
    for ( State *state : this->states() ) {
      State *copied_state = 
        state->isPseudo() ?
        new State(NULL, state->pos())
        : new State(NULL, state->getId(), state->getAttrs(), state->pos());
      // Note: the enclosing diagram is set to NULL here since it does not exists yet ! It will be updated later
      copied_states.insert(state,copied_state);
      }   
    qDebug() << "Copied states" << copied_states;
    QList<Transition *> copied_transitions;
    for ( Transition *transition : this->transitions() ) {
      State *srcState = copied_states.value(transition->getSrcState());
      State *dstState = copied_states.value(transition->getDstState());
      Transition *copied_transition = new Transition(NULL, srcState,
                                              dstState,
                                              transition->getEvent(),
                                              transition->getGuards(),
                                              transition->getActions(),
                                              transition->getLocation());
      copied_transition->setHighPriority(transition->isHighPriority());
      // Note: the enclosing diagram is set to NULL here since it does not exists yet ! It will be updated later
      copied_transitions.append(copied_transition);
      }
    qDebug() << "Copied transitions" << copied_transitions;
    QList<Iov *> copied_vars;
    for ( Iov *var : this->vars ) {
      Iov *copied_var = var->clone();
      copied_vars.append(copied_var);
      }
    QString new_name = model->freshDiagramName(name + "_"); // A1 -> A1_1, A1_2, ...
    Diagram *copied_diagram =
      new Diagram(this->model, new_name, copied_vars, copied_states.values(), copied_transitions);
    // We now can update the enclosing diagram of the copied states and transitions
    for ( State *s : copied_states.values() ) 
      s->setDiagram(copied_diagram);
    for ( Transition *t : copied_transitions) 
      t->setDiagram(copied_diagram);
    return copied_diagram;
}

Diagram::~Diagram()
{
  qDebug() << "Diagram::delete:" << this;
  for ( Iov* var: vars ) delete var;
  // States and transitions, being QGraphicsItems, are deleted by the QGraphicsScene destructor
  delete view; // Null if the view has already been destroyed (by the tab widget, when the app is closed)
}

Iov* Diagram::addVar(const QString name, const IoType type)
{
  qDebug () << "Diagram::addVar" << name << toString(type);
  Variable *var = new Variable(name, type);
  vars.append(var);
  return var;
}

void Diagram::removeVar(Iov *var)
{
  vars.removeOne(var);
  delete var;
}

void Diagram::clear(void)
{
  name = "";
  qDeleteAll(vars);
  vars.clear();
  QGraphicsScene::clear();
}

void Diagram::addState(State *state)
{
  state->setBrush(boxColor);
  addItem(state);
  updateSceneRect();
}

// The scene covers the default canvas and the diagram items, with a large margin, so that the view can always be
// centered on the diagram (the view cannot be scrolled beyond the scene rectangle). It only grows (when items are
// placed beyond it), so that the view does not jump while editing.
void Diagram::updateSceneRect()
{
  static const qreal margin = 1000;
  QRectF r = QRectF(0, 0, canvas_width, canvas_height).united(itemsBoundingRect()).adjusted(-margin, -margin, margin, margin);
  if ( ! sceneRect().contains(r) ) setSceneRect(sceneRect().united(r));
}

void Diagram::fitView(qreal maxScale)
{
  if ( ! view ) return;
  QRectF r = itemsBoundingRect();
  if ( r.isEmpty() ) return;
  view->resetTransform();
  view->fitInView(r.adjusted(-20, -20, 20, 20), Qt::KeepAspectRatio); // Small margin around the diagram
  if ( view->transform().m11() > maxScale ) // Small diagrams are not magnified too much
    view->setTransform(QTransform::fromScale(maxScale, maxScale));
  centerView();
}

// Exports the diagram, as drawn (with its layout), to a PNG or PDF file : the items, with a small margin, on a white
// background and without the selection marks
// Exported images. A diagram is drawn with a margin around its items. In a multi-diagram file, it is framed, with
// its name (and possibly its local variables) above it. The global variables can be shown in a separate frame
static const qreal exportMargin = 20;
static const qreal exportFrameInset = 6;   // Frame, within the margin
static const qreal exportFrameRadius = 10;
static const qreal exportPngResolution = 2.0; // Twice the screen size, for a sharper image
// Pixel sizes are used, so that the texts have the same size (in scene units) in PNG and PDF files
static const int exportTitlePixelSize = 18;
static const int exportTextPixelSize = 13;

static QRectF exportSource(Diagram *diagram)
{
  QRectF source = diagram->itemsBoundingRect();
  if ( ! source.isEmpty() ) source.adjust(-exportMargin, -exportMargin, exportMargin, exportMargin);
  return source;
}

// A framed part of a multi-diagram picture : a title, lines of text (variables) and possibly a diagram
struct ExportBlock
{
  QString title;       // Empty : no title nor frame (single diagram)
  QStringList lines;
  bool boxedLines = false; // Lines framed by a thinner frame (local variables)
  Diagram *diagram = nullptr;
  static const int linesPadding = 5; // Between the lines and their frame
  static QFont font(int pixelSize, bool bold)
  {
    QFont f;
    f.setPixelSize(pixelSize);
    f.setBold(bold);
    return f;
  }
  qreal titleHeight() const { return title.isEmpty() ? 0 : exportMargin + exportTitlePixelSize; }
  qreal linesHeight() const
  {
    if ( lines.isEmpty() ) return 0;
    qreal h = lines.size() * QFontMetricsF(font(exportTextPixelSize, false)).lineSpacing();
    return boxedLines ? 8 + h + 2 * linesPadding : 6 + h;
  }
  qreal diagramHeight() const { return diagram ? exportSource(diagram).height() : exportMargin; }
  QSizeF size() const
  {
    qreal w = diagram ? exportSource(diagram).width() : 0;
    if ( ! title.isEmpty() )
      w = std::max(w, QFontMetricsF(font(exportTitlePixelSize, true)).horizontalAdvance(title) + 2 * exportMargin);
    QFontMetricsF fm(font(exportTextPixelSize, false));
    for ( const QString &line: lines )
      w = std::max(w, fm.horizontalAdvance(line) + 2 * exportMargin + (boxedLines ? 2 * linesPadding : 0));
    return QSizeF(w, titleHeight() + linesHeight() + diagramHeight());
  }
  void render(QPainter &painter, QPointF topLeft) const
  {
    QSizeF s = size();
    if ( ! title.isEmpty() ) {
      painter.setPen(QPen(QColor("#808080"), 1.5));
      painter.setBrush(Qt::NoBrush);
      painter.drawRoundedRect(QRectF(topLeft, s).adjusted(exportFrameInset, exportFrameInset, -exportFrameInset,
                                                           -exportFrameInset), exportFrameRadius, exportFrameRadius);
      painter.setPen(Qt::black);
      painter.setFont(font(exportTitlePixelSize, true));
      painter.drawText(QRectF(topLeft.x() + exportMargin, topLeft.y(), s.width() - exportMargin, titleHeight()),
                       Qt::AlignLeft | Qt::AlignBottom, title);
      }
    qreal y = topLeft.y() + titleHeight();
    if ( ! lines.isEmpty() ) {
      painter.setPen(Qt::black);
      QFont f = font(exportTextPixelSize, false);
      painter.setFont(f);
      QFontMetricsF fm(f);
      qreal lineSpacing = fm.lineSpacing();
      qreal x = topLeft.x() + exportMargin;
      y += boxedLines ? 8 : 6;
      if ( boxedLines ) {
        qreal w = 0;
        for ( const QString &line: lines ) w = std::max(w, fm.horizontalAdvance(line));
        painter.setPen(QPen(QColor("#808080"), 0.75));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(x, y, w + 2 * linesPadding, lines.size() * lineSpacing + 2 * linesPadding), 5, 5);
        painter.setPen(Qt::black);
        x += linesPadding;
        y += linesPadding;
        }
      for ( const QString &line: lines ) {
        painter.drawText(QRectF(x, y, s.width() - exportMargin, lineSpacing), Qt::AlignLeft | Qt::AlignVCenter, line);
        y += lineSpacing;
        }
      if ( boxedLines ) y += linesPadding;
      }
    if ( diagram ) { // The selection is not shown
      QRectF source = exportSource(diagram);
      QList<QGraphicsItem*> selected = diagram->selectedItems();
      diagram->clearSelection();
      diagram->render(&painter, QRectF(QPointF(topLeft.x(), y), source.size()), source);
      for ( QGraphicsItem *item: selected ) item->setSelected(true);
      }
  }
};

static QStringList varLines(const QList<Iov*> &vars)
{
  QStringList lines;
  for ( Iov *v: vars ) lines << v->name + " : " + v->typeString();
  return lines;
}

// Size of [blocks] placed side by side (aligned at the top)
static QSizeF blocksSize(const QList<ExportBlock> &blocks)
{
  QSizeF size(0, 0);
  for ( const ExportBlock &b: blocks ) {
    QSizeF s = b.size();
    size = QSizeF(size.width() + s.width(), std::max(size.height(), s.height()));
    }
  return size;
}

static void renderBlocks(QPainter &painter, const QList<ExportBlock> &blocks)
{
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing);
  qreal x = 0;
  for ( const ExportBlock &b: blocks ) {
    b.render(painter, QPointF(x, 0));
    x += b.size().width();
    }
}

// Image of [blocks] side by side, [scale] times larger than the scene units
static QImage blocksImage(const QList<ExportBlock> &blocks, qreal scale)
{
  QImage image((blocksSize(blocks) * scale).toSize(), QImage::Format_ARGB32);
  image.fill(Qt::white);
  QPainter painter(&image);
  painter.scale(scale, scale);
  renderBlocks(painter, blocks);
  painter.end();
  return image;
}

// Exports [blocks] side by side (aligned at the top) in a single PNG image or PDF page
static bool exportBlocks(const QList<ExportBlock> &blocks, const QString &fname, QString *error)
{
  QSizeF size = blocksSize(blocks);
  bool ok = false;
  QString suffix = QFileInfo(fname).suffix().toLower();
  if ( suffix == "png" ) {
    ok = blocksImage(blocks, exportPngResolution).save(fname, "PNG");
    }
  else if ( suffix == "pdf" ) {
    QPdfWriter writer(fname);
    writer.setResolution(72); // 1 scene unit = 1 point
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    writer.setPageSize(QPageSize(size, QPageSize::Point));
    QPainter painter;
    if ( painter.begin(&writer) ) {
      renderBlocks(painter, blocks);
      ok = painter.end();
      }
    }
  else {
    *error = "Unsupported image format (." + suffix + "): use .png or .pdf";
    return false;
    }
  if ( ! ok ) *error = "Cannot write file " + fname;
  return ok;
}

bool Diagram::exportImage(const QString &fname, QString *error)
{
  if ( exportSource(this).isEmpty() ) { *error = "The diagram is empty"; return false; }
  ExportBlock b;
  b.diagram = this;
  return exportBlocks({ b }, fname, error);
}

bool Diagram::exportImages(const QList<Diagram*> &diagrams, const QString &fname, const QList<Iov*> *globalVars,
                           bool withLocalVars, QString *error)
{
  QList<ExportBlock> blocks;
  if ( globalVars && ! globalVars->isEmpty() ) {
    ExportBlock b;
    b.title = "Global variables";
    b.lines = varLines(*globalVars);
    blocks << b;
    }
  bool someDiagram = false;
  for ( Diagram *d: diagrams ) {
    if ( exportSource(d).isEmpty() ) continue; // Empty diagrams are skipped
    ExportBlock b;
    b.title = d->getName();
    if ( withLocalVars ) b.lines = varLines(d->getVars());
    b.boxedLines = true;
    b.diagram = d;
    blocks << b;
    someDiagram = true;
    }
  if ( ! someDiagram ) { *error = "All the diagrams are empty"; return false; }
  return exportBlocks(blocks, fname, error);
}

QImage Diagram::renderModel(const QList<Diagram*> &diagrams, qreal scale, QMap<Diagram*,QPointF> *origins)
{
  QList<ExportBlock> blocks;
  qreal x = 0;
  for ( Diagram *d: diagrams ) {
    if ( exportSource(d).isEmpty() ) continue; // Empty diagrams are skipped
    ExportBlock b;
    b.title = d->getName();
    b.diagram = d;
    blocks << b;
    origins->insert(d, QPointF(x, b.titleHeight() + b.linesHeight()) - exportSource(d).topLeft());
    x += b.size().width();
    }
  if ( blocks.isEmpty() ) return QImage();
  return blocksImage(blocks, scale);
}

void Diagram::setScale(qreal scale)
{
  if ( ! view ) return;
  view->setTransform(QTransform::fromScale(scale, scale));
  centerView();
}

void Diagram::centerView()
{
  if ( ! view ) return;
  QRectF r = itemsBoundingRect();
  view->centerOn(r.isEmpty() ? QRectF(0, 0, canvas_width, canvas_height).center() : r.center());
}

State* Diagram::addState(QPointF pos, QString id, QStringList attrs)
{
  State* state = new State(this, id, attrs);
  state->setPos(pos);
  addState(state);
  return state;
}

State* Diagram::addPseudoState(QPointF pos)
{
  State* state = new State(this); // Pseudo-state
  state->setPos(pos);
  addState(state);
  return state;
}

// Shows a warning once the current mouse event has been processed. Showing a modal message box (which runs
// a nested event loop) while processing a mouse event disturbs the mouse grab (see showPropertiesDialog)
static void deferredWarning(const QString &msg)
{
  QTimer::singleShot(0, Globals::mainWindow, [msg]() { QMessageBox::warning(Globals::mainWindow, "Error", msg); });
}

// Shows a state, transition or diagram properties dialog.
// The dialogs are application modal, so that the edited item (state, transition, diagram, variables)
// cannot be deleted or modified elsewhere while they are opened (they keep raw pointers to it).
// NOTE: these dialogs are opened from the scene mouse event handlers, some of them on a mouse _press_.
// A modal dialog shown at this point blocks the corresponding mouse _release_, which then never reaches
// the view : Qt keeps considering that the button is down in the view, and sends it all subsequent
// mouse events, so that the toolbar and the other windows become unresponsive when the dialog is closed.
// (Running a nested event loop with [exec] has the same effect).
// Hence, when a mouse button is down, the dialog is only shown once it has been released (see
// mouseReleaseEvent).
// Setting [Globals::modalPropertyDialogs] to false gets back the previous, non-modal, behavior.
void Diagram::showPropertiesDialog(QDialog *dialog)
{
  dialog->setWindowFlags(Qt::Dialog | Qt::WindowCloseButtonHint | Qt::WindowSystemMenuHint);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  if ( ! Globals::modalPropertyDialogs ) {
    dialog->show();
    return;
    }
  dialog->setWindowModality(Qt::ApplicationModal);
  if ( QGuiApplication::mouseButtons() != Qt::NoButton ) {
    if ( pendingDialog ) pendingDialog->deleteLater(); // Should not happen
    pendingDialog = dialog; // Will be shown when the button is released
    }
  else
    dialog->show();
}

void Diagram::editState(State *state)
{
  if ( state->isPseudo() ) return; // The initial pseudo-state has no editable property (and must keep its id)
  qDebug() << "Editing state" << state->getId() << "[" << state << "]";
  showPropertiesDialog(new StateProperties(state, this, view));
  state->setSelected(false);
}

void Diagram::editTransition(Transition *transition, bool justCreated)
{
  qDebug() << "Editing transition" << transition->toString();
  bool isInitial = transition->isInitial();
  QStringList inpEvents = model->getInputEvents();
  if ( !isInitial && inpEvents.isEmpty() ) {
      deferredWarning("No input event available to trigger this transition. Please define one.");
      if ( justCreated ) { // An existing transition is left unchanged
        qDebug() << "No input event. Removing transition" << transition->toString();
        removeTransition(transition);
        }
      return;
      }
  showPropertiesDialog(new TransitionProperties(transition,this,isInitial,view));
}

QList<State*> Diagram::states()
{
  QList<State*> states;
  for ( const auto item: items() )
    if ( item->type() == State::Type )
      states.append(qgraphicsitem_cast<State *>(item));
  return states;
}

QList<Transition*> Diagram::transitions()
{
  QList<Transition*> transitions;
  for ( const auto item: items() )
    if ( item->type() == Transition::Type )
      transitions.append(qgraphicsitem_cast<Transition *>(item));
  return transitions;
}

State* Diagram::initState()
{
  QList<Transition*> transitions;
  for ( const auto item: items() )
    if ( item->type() == Transition::Type ) {
      Transition *t = qgraphicsitem_cast<Transition *>(item);
      if ( t->isInitial() ) return t->getDstState();
      }
  return NULL;
}

Transition* Diagram::initTransition()
{
  QList<Transition*> transitions;
  for ( const auto item: items() )
    if ( item->type() == Transition::Type ) {
      Transition *t = qgraphicsitem_cast<Transition *>(item);
      if ( t->isInitial() ) return t;
      }
  return NULL;
}

State* Diagram::getState(QString id)
{
  foreach ( State* s, states() )
    if ( s->getId() == id ) return s;
  return NULL;
}

QString Diagram::freshStateId()
{
  // Note: a global counter cannot be used here since diagrams may have been read from files
  int n = 1;
  while ( getState(statePrefix + QString::number(n)) ) n++;
  return statePrefix + QString::number(n);
}

QList<Iov*> Diagram::getVars()
{
  return vars;
}

QStringList Diagram::getVarNames()
{
  QStringList r;
  for ( const auto var : vars )
    r.append(var->name);
  return r;
}

bool Diagram::hasPseudoState()
{
  foreach ( State* s, states() )
    if ( s->isPseudo() ) return true;
  return false;
}

void Diagram::addTransition(Transition *transition)
{
  State *srcState = transition->getSrcState();
  State *dstState = transition->getDstState();
  srcState->addTransition(transition);
  if ( dstState != srcState ) dstState->addTransition(transition); // Do _not_ add self-transitions twice !
  transition->setZValue(-1000.0);
  addItem(transition);
  transition->updateSiblings(); // The offsets of the transitions between the same states depend on their number
}

Transition* Diagram::addTransition(State* srcState,
                               State* dstState,
                               QString event,
                               QStringList guards,
                               QStringList actions,
                               State::Location location)
{
  Transition *transition = new Transition(this, srcState, dstState, event, guards, actions, location);
  addTransition(transition);
  return transition;
}

bool Diagram::event(QEvent *event)
{
  // qDebug() << "Got event " << event->type();
  switch ( event->type() ) {
    // Note. The [Enter] and [Leave] events cannot be handled by the model itself
    // because the associated action [setCursor] can only be applied to the _enclosing_ view...
    // This workaround uses signals to delegate 
    case QEvent::Enter:
      emit mouseEnter();
      return true;
    case QEVENT_LEAVE:
      emit mouseLeave();
      return true;
    default:
        break;
    }
  return QGraphicsScene::event(event);
}

void Diagram::mousePressEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
    State *state;
    Transition *transition;
    QGraphicsItem *item;
    Qt::MouseButton buttonPressed = mouseEvent->button();
    // qDebug() << "Diagram::mousePressEvent: " << buttonPressed << QGuiApplication::keyboardModifiers();
    switch ( buttonPressed ) {
    case Qt::LeftButton:
      switch ( Globals::mode ) {
        case Globals::InsertState:
          state = addState(mouseEvent->scenePos(), freshStateId(), QStringList());
          emit modelModified(); // The state is kept even if its properties dialog is cancelled
          editState(state);
          break;
        case Globals::InsertPseudoState:
          if ( ! hasPseudoState() ) {
            startState = addPseudoState(mouseEvent->scenePos());
            line = new QGraphicsLineItem(QLineF(mouseEvent->scenePos(), mouseEvent->scenePos()));
            line->setPen(QPen(lineColor, 2));
            addItem(line);
            }
          else
            deferredWarning("There's already one initial transition !\nDelete it first to add another one");
          break;
        case Globals::InsertTransition:
          line = new QGraphicsLineItem(QLineF(mouseEvent->scenePos(), mouseEvent->scenePos()));
          line->setPen(QPen(lineColor, 2));
          addItem(line);
          break;
        case Globals::InsertLoopTransition:
          item = itemAt(mouseEvent->scenePos(), QTransform());
          if ( item != NULL && item->type() == State::Type ) {
            state = qgraphicsitem_cast<State *>(item);
            if ( ! state->isPseudo() ) {
              State::Location location = state->locateEvent(mouseEvent);
              Transition *transition = addTransition(state, state, "", QStringList(), QStringList(), location);
              transition->updatePosition();
              editTransition(transition, true);
              }
            }
            break;
        case Globals::DeleteItem:
          item = itemAt(mouseEvent->scenePos(), QTransform());
          if ( item != NULL ) {
            switch ( item->type() ) {
            case Transition::Type:
              transition = qgraphicsitem_cast<Transition *>(item);
              Q_ASSERT(transition);
              removeTransition(transition);
              break;
            case State::Type:
              state = qgraphicsitem_cast<State *>(item);
              Q_ASSERT(state);
              removeState(state);
              break;
            default:
              break;
            }
          }
          break;
        case Globals::SelectItem:
            // qDebug() << "** SelectItem at" << mouseEvent->scenePos();
            // qDebug() << "** Existing items:";
            // foreach (QGraphicsItem* item, items()) 
            //   qDebug() << "     " << item << item->scenePos() << item->boundingRect();
            item = itemAt(mouseEvent->scenePos(), QTransform());
            // qDebug() << "** SelectItem got" << item;
            if ( item != NULL ) {
              // if ( QGuiApplication::keyboardModifiers().testFlag(Qt::ControlModifier) ) // LeftClick+Ctl
              //   editItem(item);
              // else
                QGraphicsScene::mousePressEvent(mouseEvent); // Default behavior (select and move, ...)
                pressPositions.clear();
                for ( QGraphicsItem *it : selectedItems() ) pressPositions.insert(it, it->pos());
              }
            else if ( view ) { // Dragging the background moves the view
              clearSelection();
              panning = true;
              panLastPos = mouseEvent->screenPos();
              view->viewport()->setCursor(Qt::ClosedHandCursor);
              }
        } // Mode
      break;
    case Qt::RightButton: // if ( mode == SelectItem ) 
      item = itemAt(mouseEvent->scenePos(), QTransform());
      qDebug() << "** RightSelectItem got" << item;
      if ( item != NULL )
        editItem(item);
      else { // The context menu of the diagram is shown when the button is released (see showPropertiesDialog)
        contextMenuPending = true;
        contextMenuPos = mouseEvent->screenPos();
        }
      break;
    default:
      break;
    } // buttonPressed
}

void Diagram::editItem(QGraphicsItem *item)
{
  Q_ASSERT(item);
  switch ( item->type() ) {
  case State::Type:
    qDebug() << "Diagram::editItem: state " << *qgraphicsitem_cast<State *>(item);
    editState(qgraphicsitem_cast<State *>(item));
    break;
  case Transition::Type:
    qDebug() << "Diagram::editItem transition" << *qgraphicsitem_cast<Transition *>(item);
    editTransition(qgraphicsitem_cast<Transition *>(item));
    break;
  default:
    break;
  }
}

void Diagram::edit()
{
  emit propertiesRequested();
}

// void Diagram::contextMenuEvent(QGraphicsSceneContextMenuEvent *contextMenuEvent)
// {
//   QGraphicsItem *item = itemAt(contextMenuEvent->scenePos(), QTransform());
//   if ( item ) {
//     item->setSelected(true);
//     editItem(item);
//     }
//   QGraphicsScene::contextMenuEvent(contextMenuEvent);
// }

void Diagram::removeState(State *state)
{
  qDebug() << "Removing state" << state->getId();
  state->removeTransitions();
  removeItem(state);
  emit modelModified();
  delete state;
}

void Diagram::removeTransition(Transition *transition)
{
  qDebug() << "Diagram::removeTransition" << transition->toString();
  State *srcState = transition->getSrcState();
  State *dstState = transition->getDstState();
  if ( transition->isInitial() ) {
    // Removing the initial pseudo-state also removes and deletes its (only) transition
    removeState(srcState);
    return;
    }
  srcState->removeTransition(transition);
  dstState->removeTransition(transition);
  removeItem(transition);
  // The offsets of the remaining transitions between the same states depend on their number
  for ( Transition *t : remove_duplicates(srcState->getTransitionsTo(dstState) + dstState->getTransitionsTo(srcState)) )
    t->updatePosition();
  emit modelModified();
  delete transition;
}

void Diagram::mouseMoveEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
  if ( panning && view ) {
    QPoint delta = mouseEvent->screenPos() - panLastPos;
    panLastPos = mouseEvent->screenPos();
    view->horizontalScrollBar()->setValue(view->horizontalScrollBar()->value() - delta.x());
    view->verticalScrollBar()->setValue(view->verticalScrollBar()->value() - delta.y());
    return;
    }
  if ( (Globals::mode == Globals::InsertTransition || Globals::mode == Globals::InsertPseudoState) && line != 0 ) {
    QLineF newLine(line->line().p1(), mouseEvent->scenePos());
    line->setLine(newLine);
    }
  else if (Globals::mode == Globals::SelectItem) {
    QGraphicsScene::mouseMoveEvent(mouseEvent);
    }
}

void Diagram::mouseReleaseEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
  if ( pendingDialog ) {
    // Show the dialog once the release event has been completely processed (see showPropertiesDialog)
    QDialog *dialog = pendingDialog;
    pendingDialog = nullptr;
    QTimer::singleShot(0, dialog, [dialog]() { dialog->show(); });
    }
  if ( contextMenuPending ) {
    contextMenuPending = false;
    QPoint pos = contextMenuPos;
    QTimer::singleShot(0, this, [this, pos]() { emit contextMenuRequested(pos); });
    }
  Qt::MouseButton buttonPressed = mouseEvent->button();
  if ( buttonPressed != Qt::LeftButton ) return;
  if ( panning ) {
    panning = false;
    if ( view ) view->viewport()->unsetCursor(); // Back to the cursor of the editing mode
    return;
    }
  if ( ! pressPositions.isEmpty() ) {
    bool moved = false;
    for ( QGraphicsItem *it : selectedItems() )
      if ( pressPositions.contains(it) && pressPositions.value(it) != it->pos() ) moved = true;
    pressPositions.clear();
    if ( moved ) {
      updateSceneRect();
      emit modelModified(); // State positions are saved in the model file
      }
    }
  if ( line != 0 && (Globals::mode == Globals::InsertTransition || Globals::mode == Globals::InsertPseudoState) ) {
    QList<QGraphicsItem *> srcStates = items(line->line().p1());
    if (srcStates.count() && srcStates.first() == line) srcStates.removeFirst();
    QList<QGraphicsItem *> dstStates = items(line->line().p2());
    if (dstStates.count() && dstStates.first() == line) dstStates.removeFirst();
    removeItem(line);
    delete line;
    State *srcState = srcStates.count() > 0 && srcStates.first()->type() == State::Type ?
      qgraphicsitem_cast<State *>(srcStates.first()) : nullptr;
    State *dstState = dstStates.count() > 0 && dstStates.first()->type() == State::Type ?
      qgraphicsitem_cast<State *>(dstStates.first()) : nullptr;
    if ( Globals::mode == Globals::InsertPseudoState ) srcState = startState; // The pseudo-state just created
    // The initial pseudo-state can only be the source of the initial transition
    bool ok = srcState && dstState && srcState != dstState && ! dstState->isPseudo()
              && ( Globals::mode == Globals::InsertPseudoState || ! srcState->isPseudo() );
    if ( ok ) {
      Transition *transition = addTransition(srcState, dstState, "", QStringList(), QStringList(), State::None);
      transition->updatePosition();
      editTransition(transition, true);
      emit modelModified();
      }
    else {
      if ( Globals::mode == Globals::InsertTransition && srcState && dstState && srcState != dstState )
        // Both ends are states, one of them being the initial pseudo-state
        deferredWarning("The initial pseudo-state can only be the source of the initial transition");
      if ( Globals::mode == Globals::InsertPseudoState && startState ) {
        // The initial pseudo-state has been created but not connected to a state
        removeItem(startState);
        delete startState;
        }
      }
    }
  line = nullptr;
  startState = nullptr;
  QGraphicsScene::mouseReleaseEvent(mouseEvent);
}

// Keyboard shortcuts (the view has the focus once it has been clicked)
void Diagram::keyPressEvent(QKeyEvent *event)
{
  switch ( event->key() ) {
  case Qt::Key_Delete:
  case Qt::Key_Backspace: // The "delete" key of Mac keyboards
    if ( ! selectedItems().isEmpty() ) {
      deleteSelectedItems();
      event->accept();
      return;
      }
    break;
  case Qt::Key_Escape:
    clearSelection();
    emit selectModeRequested();
    event->accept();
    return;
  case Qt::Key_Return:
  case Qt::Key_Enter:
    if ( selectedItems().size() == 1 ) {
      editItem(selectedItems().first());
      event->accept();
      return;
      }
    break;
  default:
    break;
  }
  QGraphicsScene::keyPressEvent(event);
}

void Diagram::deleteSelectedItems()
{
  pressPositions.clear();
  // The list is read again after each deletion : deleting a state also deletes its transitions, and deleting the
  // initial transition also deletes the initial pseudo-state (deleted items are no longer selected)
  while ( ! selectedItems().isEmpty() ) {
    QGraphicsItem *item = selectedItems().first();
    if ( item->type() == State::Type )
      removeState(qgraphicsitem_cast<State *>(item));
    else if ( item->type() == Transition::Type )
      removeTransition(qgraphicsitem_cast<Transition *>(item));
    else
      item->setSelected(false);
    }
}

// Zoom : [Ctrl]+wheel ([Cmd]+wheel on macOS) or pinch gesture. The wheel alone scrolls the view, as before.
static const qreal minScale = 0.2;
static const qreal maxScale = 3.0;

void Diagram::zoomAt(qreal factor, QPoint viewportPos)
{
  if ( ! view ) return;
  qreal current = view->transform().m11();
  qreal scale = qBound(minScale, current * factor, maxScale);
  if ( qFuzzyCompare(scale, current) ) return;
  QPointF scenePos = view->mapToScene(viewportPos);
  view->setTransform(QTransform::fromScale(scale, scale));
  // Scroll so that the scene point which was under [viewportPos] is still there
  QPoint shift = view->mapFromScene(scenePos) - viewportPos;
  view->horizontalScrollBar()->setValue(view->horizontalScrollBar()->value() + shift.x());
  view->verticalScrollBar()->setValue(view->verticalScrollBar()->value() + shift.y());
}

void Diagram::wheelEvent(QGraphicsSceneWheelEvent *event)
{
  if ( view && (event->modifiers() & Qt::ControlModifier) && event->orientation() == Qt::Vertical ) {
    zoomAt(std::pow(1.2, event->delta() / 120.0), view->viewport()->mapFromGlobal(event->screenPos()));
    event->accept();
    return;
    }
  QGraphicsScene::wheelEvent(event); // Not accepted : the view scrolls
}

bool Diagram::eventFilter(QObject *watched, QEvent *event)
{
  if ( view && watched == view->viewport() && event->type() == QEvent::NativeGesture ) {
    QNativeGestureEvent *gesture = static_cast<QNativeGestureEvent *>(event);
    if ( gesture->gestureType() == Qt::ZoomNativeGesture ) {
      zoomAt(1.0 + gesture->value(), gesture->position().toPoint());
      return true;
      }
    }
  return QGraphicsScene::eventFilter(watched, event);
}

bool Diagram::isItemChange(int type)
{
    foreach (QGraphicsItem *item, selectedItems()) {
        if (item->type() == type)
            return true;
    }
    return false;
}

QMap<QString,QString> Diagram::potentialInputs()
{
  return enclosingModel()->getInputs() + enclosingModel()->getShared(); 
}

QMap<QString,QString> Diagram::potentialOutputs()
{
  return enclosingModel()->getOutputs() + enclosingModel()->getShared(); 
}

// QMap<QString,QString> Diagram::actualInputs()
// {
//   QPair<QMap<QString,QString>,QMap<QString,QString>> ios = actualIos();
//   for (const auto &key : ios.second.keys()) // Remove all outputs from the inputs (these will be listed as inouts)
//     ios.first.remove(key);
//   return actualIos().first;
// }

// QMap<QString,QString> Diagram::actualOutputs()
// {
//   QPair<QMap<QString,QString>,QMap<QString,QString>> ios = actualIos();
//   for (const auto &key : ios.first.keys()) // Remove all inputs from the outputs (these will be listed as inouts)
//     ios.second.remove(key);
//   return actualIos().second;
// }

// QMap<QString,QString> Diagram::actualInOuts()
// {
//   QPair<QMap<QString,QString>,QMap<QString,QString>> ios = actualIos();
//   QMap<QString,QString> r;
//   for (const auto &key : ios.first.keys()) // Find all inputs also listed as outputs
//     if ( ios.second.contains(key) ) 
//       r.insert(key,ios.first.value(key));
//   return r;
// }

QMap<QString,QMap<QString,QString>> Diagram::actualIos()
{
  qDebug () << "** Computing actual IOs for diagram " << name;
  QMap<QString,QString> inps, outps, inouts;
  QMap<QString,QMap<QString,QString>> res;
  for ( Transition *t : transitions() ) {  
    QPair<QMap<QString,QString>,QMap<QString,QString>> vars = t->varsOf();
    qDebug() << "Adding inputs from transition " << t->toString() << " : " << vars.first;
    qDebug() << "Adding outputs from transition " << t->toString() << " : " << vars.second;
    inps.insert(vars.first); 
    outps.insert(vars.second); 
    }
  for ( State *s : states() ) {
    QPair<QMap<QString,QString>,QMap<QString,QString>> vars = s->varsOf();
    qDebug() << "Adding IOs from state " << s->getId() << " : " << vars.second;
    outps.insert(vars.second);   
    }
  for (const auto &key : inps.keys() ) // Find all inputs also listed as outputs
    if ( outps.contains(key) ) {
      inouts.insert(key,inps.value(key)); // .. add them to inouts
      inps.remove(key);                   // .. and remove them from inputs and outputs
      outps.remove(key);                   // .. and remove them from inputs and outputs
      }
  qDebug () << "Actual inputs are " << inps;
  qDebug () << "Actual outputs are " << outps;
  qDebug () << "Actual inouts are " << inouts;
  res.insert("inputs", inps);
  res.insert("outputs", outps);
  res.insert("inouts", inouts);
  return res;
}

QMap<QString,QString> Diagram::localVars()
{
  QMap<QString,QString> r;
  for ( const auto v : vars )
    r.insert(v->name,v->typeString());
  return r;
}

// Checking

bool Diagram::check()
{
  if ( name.isEmpty() ) {
    Globals::compiler->report_error("Diagram checking", "Current diagram", "No name specified for diagram");
    return false;
    }
  if ( ! initState() || ! initTransition() ) {
    Globals::compiler->report_error("Diagram checking", "Diagram " + name, "No initial state/transition");
    return false;
    }
  for ( Transition *t : transitions() ) 
    if ( ! t->check() ) return false;
  for ( State *s : states() ) 
    if ( ! s->check() ) return false;
  return true;
}

// Reading and saving

Diagram* Diagram::fromJson(nlohmann::json& json, Model *model)
{
    qDebug() << "Reading diagram from JSON state";

    QString name = QString::fromStdString(json.at("name"));

    // The states, transitions and variables read are owned by these temporary containers until the diagram
    // is built, so that they are deleted if reading fails (exception)
    std::map<std::string, std::unique_ptr<State>> states;
    for ( auto & json_state : json.at("states") ) {
      std::string id = json_state.at("id");
      std::string attrs = json_state.at("attr");
      qreal x =  json_state.at("x");
      qreal y =  json_state.at("y");
      std::unique_ptr<State> state;
      if ( id == State::initPseudoId.toStdString() )
        state = std::make_unique<State>(nullptr, QPointF(x,y));
      // Note: the enclosing diagram is set to NULL here since it does not exists yet. It will be updated later
      else 
        state = std::make_unique<State>(nullptr, QString::fromStdString(id),
                          QString::fromStdString(attrs).split(",",SKIP_EMPTY_PARTS),
                          QPointF(x,y));
      // Note: the enclosing diagram is set to NULL here since it does not exists yet. It will be updated later
      states[id] = std::move(state); // Note: if the id is duplicated, the last state read is kept
      }   

    std::vector<std::unique_ptr<Transition>> transitions;
    for ( auto & json_transition : json.at("transitions") ) {
      std::string src_state = json_transition.at("src_state");
      std::string dst_state = json_transition.at("dst_state");
      std::string event = json_transition.at("event");
      std::string guards = json_transition.at("guard");
      std::string actions = json_transition.at("actions");
      State::Location location;
      switch ( (int)json_transition.at("location") ) {
        case 1: location = State::North; break;
        case 2: location = State::South; break;
        case 3: location = State::East; break;
        case 4: location = State::West; break;
        default: location = State::None; break;
        }
      if ( states.count(src_state) == 0 || states.count(dst_state) == 0 )
        throw std::invalid_argument("Diagram::fromJson: invalid state id");
      State *srcState = states.at(src_state).get();
      State *dstState = states.at(dst_state).get();
      auto transition = std::make_unique<Transition>(nullptr, 
      // Note: the enclosing diagram is set to NULL here since it does not exists yet. It will be updated later
                                              srcState, dstState,
                                              QString::fromStdString(event),
                                              QString::fromStdString(guards).split(",",SKIP_EMPTY_PARTS),
                                              QString::fromStdString(actions).split(",",SKIP_EMPTY_PARTS),
                                              location);
      // Absent from the files written before the priorities were introduced : low priority
      transition->setHighPriority(json_transition.value("high_priority", false));
      transitions.push_back(std::move(transition));
      }

    std::vector<std::unique_ptr<Iov>> vars;
    for ( auto & json_var : json.at("vars") ) {
      QString name = QString::fromStdString(json_var.at("name"));
      QString size;
      if ( std::optional<IoType> type = ioTypeFromString(QString::fromStdString(json_var.at("type")), &size) ) {
        vars.push_back(std::make_unique<Variable>(name, type.value()));
        vars.back()->size = size;
        }
      else
        throw std::invalid_argument("Diagram::fromJson: invalid type");
      }

    // ... and, if (and only if) parsing succeeds, we build the diagram, which takes ownership of them
    QList<State*> diagram_states;
    for ( auto & s : states ) diagram_states.append(s.second.release());
    QList<Transition*> diagram_transitions;
    for ( auto & t : transitions ) diagram_transitions.append(t.release());
    QList<Iov*> diagram_vars;
    for ( auto & v : vars ) diagram_vars.append(v.release());
    Diagram *diagram = new Diagram(model, name, diagram_vars, diagram_states, diagram_transitions);
    for ( State *s : diagram_states ) // We now can update the enclosing diagram of the read states 
      s->setDiagram(diagram);
    for ( Transition *t : diagram_transitions) // We now can update the enclosing diagram of the read transition 
      t->setDiagram(diagram);
    return diagram;
}

void Diagram::toJson(nlohmann::json& json_top, bool snapshot)
{
    json_top["name"] = this->name.toStdString();

    json_top["vars"] = nlohmann::json::array();
    int cnt = 1;
    for ( const Iov* io: this->vars ) {
      nlohmann::json json;
      if ( io->name == "" && ! snapshot ) {
        QMessageBox::warning(Globals::mainWindow, "Warning", tr("Var #%1").arg(cnt) + " has no name. Ignoring it");
        continue;
        }
      json["name"] = io->name.toStdString(); 
      json["type"] = io->typeString().toStdString(); 
      json_top["vars"].push_back(json);
      cnt++;
      }

    json_top["states"] = nlohmann::json::array();
    for ( const auto item: items() ) {
      if ( item->type() == State::Type ) {
        State* state = qgraphicsitem_cast<State *>(item);
        nlohmann::json json;
        json["id"] = state->getId().toStdString(); 
        json["attr"] = state->getAttrs().join(",").toStdString(); // Use "," as separator for compatibility with existing .fsd files
        json["x"] = state->scenePos().x(); 
        json["y"] = state->scenePos().y(); 
        json_top["states"].push_back(json);
        }
      }

    json_top["transitions"] = nlohmann::json::array();
    for ( const auto item: items() ) {
      if ( item->type() == Transition::Type ) {
        Transition* transition = qgraphicsitem_cast<Transition *>(item);
        nlohmann::json json;
        json["src_state"] = transition->getSrcState()->getId().toStdString();
        json["dst_state"] = transition->getDstState()->getId().toStdString();
        json["event"] = transition->getEvent().toStdString();
        json["guard"] = transition->getGuards().join(",").toStdString(); // Use "," as separator for compatibility with existing .fsd files
        json["actions"] = transition->getActions().join(",").toStdString(); // Use "," as separator for compatibility with existing .fsd files
        json["location"] = transition->getLocation();
        if ( transition->isHighPriority() ) json["high_priority"] = true; // Only when set (default : false)
        json_top["transitions"].push_back(json);
        }
      }
}

// DOT export

QString dotTransitionLabel(QString label, QString lrpad="")
{
  QStringList l = label.split("/",SKIP_EMPTY_PARTS);
  if ( l.length() != 2 ) return label;
  int n = std::max(l.at(0).length(), l.at(1).length());
  return lrpad + l.at(0) + lrpad
       + "\n" + lrpad + QString(n, '_') + lrpad  + "\n"
       + lrpad + l.at(1) + lrpad;
}

QString Diagram::qual_id(QString id) { return id + "_" + name; }

void Diagram::exportDot(QTextStream &os)
{
  if ( ! vars.isEmpty() ) 
    os << qual_id("_vars") << " [label=\"" << toString(vars,"\\l") << "\", shape=rect, style=rounded]\n";
  for ( const auto item: items() ) {
    if ( item->type() == State::Type ) {
      State* state = qgraphicsitem_cast<State *>(item);
      QString id = state->getId();
      if ( state->isPseudo() ) {
        os << qual_id(id) << " [shape=point]\n";
        }
      else {
        QStringList attrs = state->getAttrs();
        QString lbl = id;
        foreach ( QString attr, attrs) lbl += "\n" + attr;
        os << qual_id(id) << " [label=\"" << lbl <<  "\", shape=circle, style=solid]\n";
        }
      }
    }
  for ( const auto item: items() ) {
    if ( item->type() == Transition::Type ) {
      Transition* transition = qgraphicsitem_cast<Transition *>(item);
      QString src_id = transition->getSrcState()->getId();
      QString dst_id = transition->getDstState()->getId();
      QString label = dotTransitionLabel(transition->getLabel());
      os << qual_id(src_id) << " -> " << qual_id(dst_id) << " [label=\"" << label << "\"]\n";
      }
    }
}

// RFSM export


QString stringOfTransition(Transition *t, bool abbrev=false)
{
  QString ss;
  ss = t->getSrcState()->getId() + " -> " + t->getDstState()->getId();
  if ( ! abbrev ) {
    if ( ! t->getEvent().isEmpty() ) ss += " on " + t->getEvent();
    if ( ! t->getGuards().isEmpty() ) {
      QStringList guards = t->getGuards();
      if ( guards.length() > 1 ) {
        for ( int i = 0; i<guards.length(); i++ )
          guards.replace(i, "(" + guards.at(i) + ")"); 
        }
      ss += " when " + guards.join(".");
      }
    if ( ! t->getActions().isEmpty() ) ss += " with " + t->getActions().join(",");
    }
  return ss;
}


QString stringOfState(State *s)
{
  QString ss;
  ss = s->getId();
  QStringList attrs = s->getAttrs();
  if ( ! attrs.isEmpty() ) 
    ss += " where " + attrs.join(" and ");
  return ss;
}

// QList<Iov*> getActualIos(QList<Iov*> global_ios)
// // Extract, from the list [global_ios] those used in the guards and actions
// {
//   QList<Iov*> result;
//   for ( Transition* transition : transitions() ) {
//   }
// }

void exportRfsmInstanceIo(QMap<QString,QString>& ios, bool& first, QTextStream& os)
{
  for (auto i = ios.cbegin(), end = ios.cend(); i != end; ++i) {
    if ( !first ) os << ", ";
    os << i.key(); // name
    first = false;
  }
}

void Diagram::exportRfsmInstance(QTextStream& os)
{
  QMap<QString,QMap<QString,QString>> ios = actualIos();
  QMap<QString,QString> inps = ios.value("inputs");
  QMap<QString,QString> outps = ios.value("outputs");
  QMap<QString,QString> inouts = ios.value("inouts");
  os << "fsm " << name << " = " << name << "(";
  bool first = true;
  exportRfsmInstanceIo(inps, first, os); // Note: fixed order: inputs, then outputs, then inouts (all by QMap ascending order)
  exportRfsmInstanceIo(outps, first, os); 
  exportRfsmInstanceIo(inouts, first, os); 
  os << ")\n";
}

void exportRfsmModelIo(QMap<QString,QString>& ios, bool& first, QTextStream& os, QString cat, QString indent)
{
      for (auto i = ios.cbegin(), end = ios.cend(); i != end; ++i) {
            if(!first) os << "," << "\n";
            os << indent;
            os << cat << i.key() << ": " << i.value();
            first = false;
        }
}

bool Diagram::exportRfsmModel(QTextStream& os)
{
    QString indent = QString(2, ' ');
    bool first;
    if ( check() == false ) return false;
    QMap<QString,QMap<QString,QString>> ios = actualIos();
    QMap<QString,QString> inps = ios.value("inputs");
    QMap<QString,QString> outps = ios.value("outputs");
    QMap<QString,QString> inouts = ios.value("inouts");
    os << "fsm model " << name << "(";
    if ( inps.size() + outps.size() > 0 ) {
      os << "\n";
      first = true;
      exportRfsmModelIo(inps, first, os, "in  ", indent); // Note: fixed order: inputs, then outputs, then inouts (all by QMap ascending order)
      exportRfsmModelIo(outps, first, os, "out ", indent);
      exportRfsmModelIo(inouts, first, os, "inout ", indent);
      os << "\n" << indent <<  ")" << "\n";
      }
    else
      os << ")" << "\n";

    os << "{" << "\n";

    os << indent << "states: ";
    first = true;
    for ( State* state : states()) {
        if ( state->isPseudo() ) continue;
        if(!first) os << ", " ;
        os << stringOfState(state);
        first = false;
        }
    os << ";" << "\n";

    if(!vars.isEmpty()) 
      os << indent << "vars: " << toString(vars) <<  ";" << "\n";

    os << indent;
    os << "trans: ";
    first = true;

    for ( Transition* transition : transitions() ) {
        if ( transition->getSrcState()->isPseudo() ) continue;
        os << indent << "\n  " << (transition->isHighPriority() ? "! " : "| ") << stringOfTransition(transition);
        first = false;
        }
    os << ";" << "\n";

    State* iState = initState();
    Transition* iTransition = initTransition();
    Q_ASSERT(iState);  // This has been checked by [check]
    Q_ASSERT(iTransition);
    os << indent << "itrans: " << "\n";
    os << indent << "| -> " << iState->getId();
    qDebug() << "iacts=" << iTransition->getActions();
    if ( ! iTransition->getActions().isEmpty() ) os << " with " << iTransition->getActions().join(",");
    os << ";" << "\n";
    os << "}\n";
    return true;
}

void Diagram::dump() // For debug only
{
  qDebug() << "Diagram " << name;
  qDebug() << "  vars =";
  foreach ( Iov* var, vars )
    qDebug() << "    " <<  var->name;
  qDebug() << "  states =";
  foreach ( State* s, states() )
    qDebug() << "    " << *s;
  qDebug() << "  transitions =";
  foreach ( Transition* t, transitions() )
    qDebug() << "    " << *t;
  if ( initState() ) qDebug() << "  initial state =" << *initState();
  if ( initTransition() ) qDebug() << "  initial transition =" << *initTransition();
}
