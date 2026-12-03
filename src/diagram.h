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

#pragma once

#include <QStringListModel>
#include <QTextStream>
#include <QImage>
#include <QMap>
#include <QGraphicsScene>
#include <QPointer>
#include <QGraphicsView>
#include <QDialog>

#include "state.h"
#include "iov.h"
#include "response.h"
#include "include/nlohmann_json.h"

QT_BEGIN_NAMESPACE
class QGraphicsSceneMouseEvent;
class QPointF;
class QGraphicsLineItem;
class QFont;
class QColor;
class Model;
class QTabWidget;
QT_END_NAMESPACE

class Diagram : public QGraphicsScene
{
    Q_OBJECT
public:
    // A diagram has no Qt parent: it is owned (and deleted) by its enclosing model only
    explicit Diagram(Model *enclosingModel, QString name);
    explicit Diagram(Model *enclosingModel, QString name, QList<Iov*> vars, QList<State*> states, QList<Transition*> transitions);
    ~Diagram();

    QString getName() const { return name; }
    void setName(QString n) { name = n; }
    QGraphicsView* getView() const { return view; }
    void setView(QGraphicsView* v) { view = v; }
    Model *enclosingModel() { return model; }

    Diagram *duplicate();

    void clear(void);

    Iov* addVar(const QString name, const IoType type);
    void removeVar(Iov *io);
    QList<Iov*> getVars();
    QStringList getVarNames();
    QMap<QString,QString> potentialInputs();   // All potential inputs (excluding local variables)
    QMap<QString,QString> potentialOutputs();  // All potential outputs (excluding local variables)
    QMap<QString,QString> localVars();
    // QMap<QString,QString> actualInputs(); // Inputs actually refered to in transitions (guards and action RHSs)
    // QMap<QString,QString> actualOutputs(); // Outputs actually refered to in transitions (action LHSs) and state valuations
    // QMap<QString,QString> actualInOuts(); // Inputs being also outputs (typically, global shared variables)

    QList<State*> states();
    QList<Transition*> transitions();
    State* initState();
    Transition* initTransition();

    State* getState(QString id);
    void centerView(); // Centers the view on the diagram items
    void fitView(qreal maxScale); // Scales (up to [maxScale]) and centers the view so that the whole diagram is visible
    bool exportImage(const QString &fname, QString *error); // PNG or PDF image of the diagram, after the suffix of [fname]
    // A single PNG image or PDF page showing all the [diagrams] side by side, each framed and preceded by its name
    // (and by its local variables if [withLocalVars]). The [globalVars], if given, are shown in a separate frame
    // Picture of [diagrams] side by side, with their names (as in a single-file model export), [scale] times larger
    // than the scene units. [origins] receives, for each diagram drawn, the position of its scene origin in the
    // picture (in scene units). Null image if all the diagrams are empty
    static QImage renderModel(const QList<Diagram*> &diagrams, qreal scale, QMap<Diagram*,QPointF> *origins);
    static bool exportImages(const QList<Diagram*> &diagrams, const QString &fname, const QList<Iov*> *globalVars,
                             bool withLocalVars, QString *error);
    void setScale(qreal scale); // Scales and centers the view
    void updateSceneRect(); // Makes the scene cover the diagram items, with a large margin (see diagram.cpp)
    QString freshStateId(); // First identifier "S<n>" not used in this diagram
    bool hasPseudoState();

    void removeState(State *state);
    void removeTransition(Transition *transition);

    void save(nlohmann::json json_res);

    void edit(); // Shows the properties of the diagram (in the "Diagram" panel of the main window)

    bool check();
  //Fragment::Context build_context();

    void dump(); // for debug only

    void exportDot(QTextStream &os);
    bool exportRfsmModel(QTextStream& os); // Returns false if the diagram is not valid (the user has been told why)
    void exportRfsmInstance(QTextStream& os);

    static Diagram* fromJson(nlohmann::json& json, Model *model);
    // This function is declared as static because it will be called a non-instance context in Model::readFromFile
    void toJson(nlohmann::json& json, bool snapshot = false); // [snapshot] : see Model::toJsonString

signals:
    void mouseEnter(void);
    void mouseLeave(void);
    void modelModified(void);
    void propertiesRequested(void); // See edit()
    void contextMenuRequested(QPoint screenPos); // Right-click on the background of the diagram
    void selectModeRequested(void); // [Escape] key

protected:
    QString qual_id(QString id);
    bool event(QEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *mouseEvent) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *mouseEvent) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *mouseEvent) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QGraphicsSceneWheelEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override; // Pinch gestures on the view
    void editItem(QGraphicsItem *item);
    void deleteSelectedItems();
    void zoomAt(qreal factor, QPoint viewportPos); // Scales the view, keeping the point at [viewportPos] in place
//  void contextMenuEvent(QGraphicsSceneContextMenuEvent *contextMenuEvent) override;

    void addState(State *state);
    void addTransition(Transition *transition);
    void editState(State *state);
    void editTransition(Transition *transition, bool justCreated = false);
    bool check_transition(Transition *t);

    QMap<QString,QMap<QString,QString>> actualIos();

    void export_rfsm_model(QTextStream& os);
    void export_rfsm_testbench(QTextStream& os);
    
    static QString statePrefix;

private:
    void showPropertiesDialog(QDialog *dialog);
    bool panning = false; // Background dragged in SelectItem mode (moves the view)
    QPoint panLastPos; // Last mouse position while panning (screen coordinates)
    QPointer<QDialog> pendingDialog; // Modal dialog waiting for the mouse button to be released (see showPropertiesDialog)
    bool contextMenuPending = false; // Context menu waiting for the mouse button to be released (idem)
    QPoint contextMenuPos; // Where it must be shown (screen coordinates)
    bool isItemChange(int type);
    State* addState(QPointF pos, QString id, QStringList attrs);
    State* addPseudoState(QPointF pos);
    Transition* addTransition(State* srcState, State* dstState,
                              QString event, QStringList guards, QStringList actions,
                              State::Location location);

    QString name;
    Model *model; 
    QPointer<QGraphicsView> view; // Owned by the diagram (deleted with it); may have been destroyed by the tab widget at exit
    QList<Iov*> vars; // Local variables (IOs and global vars are part of the enclosing model)
    
    QGraphicsLineItem *line = nullptr;  // Line being drawn
    State *startState = nullptr;  // Initial pseudo-state being connected (between mouse press and release)
    QHash<QGraphicsItem*,QPointF> pressPositions; // Positions of the selected items at mouse press (SelectItem mode)

    static QColor lineColor;
    static QColor boxColor;
    static const int canvas_width;
    static const int canvas_height;
};

