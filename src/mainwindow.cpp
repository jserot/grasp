/***********************************************************************/
/*                                                                     */
/*       This file is part of the Grasp software package               */
/*                                                                     */
/*  Copyright (c) 2025-present, Jocelyn SEROT (jocelyn.serot@uca.fr)   */
/*                       All rights reserved.                          */
/*                                                                     */
/*    This source code is licensed under the license found in the      */
/*      LICENSE file in the root directory of this source tree.        */
/*                                                                     */
/***********************************************************************/

#include "globals.h"
#include "transition.h"
#include "state.h"
#include "model.h"
#include "mainwindow.h"
#include <QCloseEvent>
#include "imageViewer.h"
#include "vcdViewer.h"
#include "animation.h"
#include "textViewer.h"
#include "textsViewer.h"
#include "compilerPaths.h"
#include "compilerOptions.h"
#include "commandExec.h"
#include "compiler.h"
#include "debug.h"
#include "modelProperties.h"
#include "appFiles.h"

#include <QtWidgets>
#include <QVariant>
#include <QListWidget>

const QString MainWindow::title = "Grasp";

MainWindow::MainWindow()
{
    // Non-GUI setup

    Globals::mainWindow = this;
    Globals::compilerPaths = new CompilerPaths(this);
    connect(Globals::compilerPaths, SIGNAL(compilerPathChanged(QString)), this, SLOT(compilerPathUpdated(QString)));
    Globals::compilerOptions = new CompilerOptions(this);
    Globals::initDir = Globals::compilerPaths->getPath("INITDIR");

    // Start compiler server
    Globals::compiler = new Compiler(this);
    connect(Globals::compiler, &Compiler::serverError, this, &MainWindow::serverError);
    // The server is started once the event loop is running, because starting it may open a
    // (modal) error dialog. On macOS, a modal dialog opened before the event loop starts
    // prevents popup windows (such as combo box lists) from being displayed afterwards.
    QTimer::singleShot(0, this, [this]() {
      Globals::compiler->startServer();
      QTimer::singleShot(300, this, [this]() { checkCompilerVersion(); }); // Allow 300ms delay for server to start up
    });

    Globals::executor = new CommandExec(); // For other programs (graphviz, ...)

    model = nullptr;

    // GUI setup

    createActions();
    createMenus();
    createToolbar();

    QHBoxLayout *layout = new QHBoxLayout;

    // Diagram tabs

    diagrams = new QTabWidget();
    diagrams->setMinimumHeight(400);
    diagrams->setMinimumWidth(300);
    diagrams->setDocumentMode(false);
    diagrams->setTabsClosable(true);
    diagrams->setMovable(true);
    Globals::diagrams = diagrams;

    connect(diagrams, SIGNAL(tabCloseRequested(int)), this, SLOT(closeDiagram(int)));
    connect(diagrams, &QTabWidget::currentChanged, this, &MainWindow::currentDiagramChanged);
    //connect(diagrams, SIGNAL(currentChanged(int)), this, SLOT(diagramTabChanged(int)));
    //connect(diagrams, SIGNAL(tabBarDoubleClicked(int)), this, SLOT(diagramTabChangeName(int)));

    layout->addWidget(diagrams);

    //setCentralWidget(diagrams);
    QWidget *widget = new QWidget;
    widget->setLayout(layout);
    setCentralWidget(widget);

    // Dock window
    dock = NULL; // The dock window will be created (by [createDockWindow]) when creating or reading a model from file

    // Status bar

    statusBar = new QStatusBar;
    setStatusBar(statusBar);

    // Final initialisations

    setWindowTitle(title);
    setUnifiedTitleAndToolBarOnMac(true);

    initCursors();

    updateActions(); // Most of actions will be disabled before a model is created / read from file

    unsaved_changes = false;
}

MainWindow::~MainWindow()
{
  // The model (and its diagrams) are deleted after this : the diagram panel must not follow the closed tabs
  disconnect(diagrams, nullptr, this, nullptr);
  if ( diagram_panel ) diagram_panel->setDiagram(nullptr);
  if ( Globals::compiler ) {
    Globals::compiler->close();
    delete Globals::compiler; // This will shutdown the compiler server
    }
  // Note: the trace file is closed in main(), since messages are still emitted after this (when deleting the model)
}

Diagram *MainWindow::currentDiagram()
{
  int index = diagrams->currentIndex();
  if ( index < 0 ) return nullptr; // All diagram tabs have been closed
  QGraphicsView *view = qobject_cast<QGraphicsView*>(diagrams->widget(index));
  Q_ASSERT(view);
  return qobject_cast<Diagram*>(view->scene());
}

void MainWindow::modelModified()
{
  qDebug() << "MainWindow::modelModified called by " << sender();
  updateActions();
  setUnsavedChanges(true);
  // The snapshot is recorded once the current event has been processed, so that it includes all the changes made
  // by the operation (some of them are notified before being completed)
  if ( ! snapshotPending && ! restoring ) {
    snapshotPending = true;
    QTimer::singleShot(0, this, &MainWindow::recordSnapshot);
    }
}

void MainWindow::compilerPathUpdated(QString path)
{
  qDebug() << "Compiler path updated to" << path;
  // Globals::compiler->setPath(path);
  // TO FIX : close and relaunch server here !
}

void MainWindow::about()
{
    QMessageBox::about(this,
      "About Grasp",
      "<p>Finite State Diagram Editor, Simulator and Compiler</p>\
          <p>version " + Globals::version + "</p>\
         <p><a href=\"github.com/jserot/grasp\">github.com/jserot/grasp</a></p>\
         <p>(C) J. Sérot (jocelyn.serot@uca.fr), 2025-now");
}

// Actions

void MainWindow::createActions()
{
    aboutAction = new QAction(tr("About"), this);
    aboutAction->setShortcut(tr("F1"));
    connect(aboutAction, SIGNAL(triggered()), this, SLOT(about()));

    exitAction = new QAction(tr("Q&uit"), this);
    exitAction->setShortcuts(QKeySequence::Quit);
    connect(exitAction, SIGNAL(triggered()), this, SLOT(quit()));

    newModelAction = new QAction(QIcon(":/images/new.png"), tr("&New model"), this);
    newModelAction->setShortcuts(QKeySequence::New);
    newModelAction->setToolTip(tr("Start a new model"));
    connect(newModelAction, SIGNAL(triggered()), this, SLOT(newModel()));

    openFileAction = new QAction(QIcon(":/images/open.png"), "&Open model", this);
    openFileAction->setShortcut(QKeySequence::Open);
    openFileAction->setToolTip(tr("Open an existing model"));
    connect(openFileAction, SIGNAL(triggered()), this, SLOT(openFile()));
 
    saveFileAction = new QAction(QIcon(":/images/save.png"), "&Save model", this);
    saveFileAction->setShortcut(QKeySequence::Save);
    saveFileAction->setToolTip(tr("Save current model"));
    connect(saveFileAction, SIGNAL(triggered()), this, SLOT(save()));
 
    saveFileAsAction = new QAction(QIcon(":/images/save.png"), "&Save as", this);
    saveFileAsAction->setShortcut(QKeySequence::SaveAs);
    saveFileAction->setToolTip(tr("Save current model as..."));
    connect(saveFileAsAction, SIGNAL(triggered()), this, SLOT(saveAs()));
 
    checkDiagramAction = new QAction(tr("Check current diagram"), this);
    checkDiagramAction->setShortcut(tr("Ctrl+A"));
    saveFileAction->setToolTip(tr("Check current diagram"));
    connect(checkDiagramAction, SIGNAL(triggered()), this, SLOT(checkDiagram()));

    checkModelAction = new QAction(tr("Check model"), this);
    checkModelAction->setShortcut(tr("Ctrl+K"));
    saveFileAction->setToolTip(tr("Check model"));
    connect(checkModelAction, SIGNAL(triggered()), this, SLOT(checkModelCmd()));

    checkModelWithStimuliAction = new QAction(tr("Check model and stimuli"), this);
    checkModelWithStimuliAction->setShortcut(tr("Ctrl+Shift+K"));
    // checkModelWithStimuliAction->setToolTip(tr("Check model and stimuli"));
    connect(checkModelWithStimuliAction, SIGNAL(triggered()), this, SLOT(checkModelWithStimuliCmd()));

    renderDotAction = new QAction(QIcon(":/images/compileDot.png"), tr("Generate DOT representation"), this);
    renderDotAction->setToolTip(tr("Generate single DOT representation (with diagrams as sub-graphs)"));
    renderDotAction->setShortcut(tr("Ctrl+R"));
    connect(renderDotAction, SIGNAL(triggered()), this, SLOT(renderDot()));

    renderDotsAction = new QAction(QIcon(":/images/compileDot.png"), tr("Generate separate DOT representations"), this);
    renderDotsAction->setToolTip(tr("Generate separate DOT representations (one graph per diagram)"));
    renderDotsAction->setShortcut(tr("Ctrl+Shift+R"));
    connect(renderDotsAction, SIGNAL(triggered()), this, SLOT(renderDots()));

    generateRfsmModelAction = new QAction(tr("Generate RFSM code (model only)"), this);
    connect(generateRfsmModelAction, SIGNAL(triggered()), this, SLOT(generateRfsmModel()));

    generateRfsmTestbenchAction = new QAction(tr("Generate RFSM code (model+testbench) "), this);
    connect(generateRfsmTestbenchAction, SIGNAL(triggered()), this, SLOT(generateRfsmTestbench()));

    generateCTaskAction = new QAction(QIcon(":/images/compileCTask.png"),tr("Generate CTask code"), this);
    generateCTaskAction->setToolTip(tr("Generate CTask code"));
    connect(generateCTaskAction, SIGNAL(triggered()), this, SLOT(generateCTask()));

    generateSystemCModelAction = new QAction(QIcon(":/images/compileSystemC.png"),tr("Generate SystemC code (model only)"), this);
    generateSystemCModelAction->setToolTip(tr("Generate SystemC code"));
    connect(generateSystemCModelAction, SIGNAL(triggered()), this, SLOT(generateSystemCModel()));

    generateSystemCTestbenchAction = new QAction(tr("Generate SystemC code (model+testbench)"), this);
    connect(generateSystemCTestbenchAction, SIGNAL(triggered()), this, SLOT(generateSystemCTestbench()));

    generateVHDLModelAction = new QAction(QIcon(":/images/compileVHDL.png"),tr("Generate VHDL code (model only)"), this);
    generateVHDLModelAction->setToolTip(tr("Generate VHDL code"));
    connect(generateVHDLModelAction, SIGNAL(triggered()), this, SLOT(generateVHDLModel()));

    generateVHDLTestbenchAction = new QAction(tr("Generate VHDL code (model+testbench)"), this);
    connect(generateVHDLTestbenchAction, SIGNAL(triggered()), this, SLOT(generateVHDLTestbench()));

    runSimulationAction = new QAction(QIcon(":/images/runSimulation.png"),tr("Run simulator"), this);
    runSimulationAction->setToolTip(tr("Simulate and open VCD viewer"));
    connect(runSimulationAction, SIGNAL(triggered()), this, SLOT(runSimulation()));

    generateAnimationAction = new QAction(tr("Generate animation"), this);
    generateAnimationAction->setToolTip(tr("Simulate and write an animation of the model (HTML page, opened in the web browser)"));
    connect(generateAnimationAction, SIGNAL(triggered()), this, SLOT(generateAnimation()));

    pathConfigAction = new QAction(tr("Compiler and tools"), this);
    connect(pathConfigAction, SIGNAL(triggered()), this, SLOT(setCompilerPaths()));

    compilerOptionsAction = new QAction(tr("Compiler options"), this);
    connect(compilerOptionsAction, SIGNAL(triggered()), this, SLOT(setCompilerOptions()));

    modelActions = new QActionGroup(this);

    addDiagramAction = new QAction(QIcon(":/images/page.png")," Add diagram to model", modelActions);
    connect(addDiagramAction, SIGNAL(triggered()), this, SLOT(newDiagram()));

    duplDiagramAction = new QAction(QIcon(":/images/page.png")," Duplicate current diagram", modelActions);
    connect(duplDiagramAction, SIGNAL(triggered()), this, SLOT(duplicateDiagram()));
    exportDiagramAction = new QAction(tr("Export current diagram as image..."), this);
    connect(exportDiagramAction, &QAction::triggered, this, &MainWindow::exportDiagram);
    exportModelAction = new QAction(tr("Export model as images..."), this);
    connect(exportModelAction, &QAction::triggered, this, &MainWindow::exportModel);

    // dumpModelAction = new QAction("Dump", modelActions); // For debug only
    // connect(dumpModelAction, SIGNAL(triggered()), this, SLOT(dumpModel())); // For debug only

    diagramActions = new QActionGroup(this);

    selectItemAction = new QAction(QIcon(":/images/select.png")," Select item", diagramActions);
    addStateAction = new QAction(QIcon(":/images/state.png")," Add state", diagramActions);
    addInitStateAction = new QAction(QIcon(":/images/initstate.png")," Add initial state", diagramActions);
    addTransitionAction = new QAction(QIcon(":/images/transition.png")," Add transition", diagramActions);
    addSelfTransitionAction = new QAction(QIcon(":/images/loop.png")," Add self transition", diagramActions);
    deleteItemAction = new QAction(QIcon(":/images/delete.png")," Delete item", diagramActions);

    selectItemAction->setData(QVariant::fromValue((int)Globals::SelectItem));
    addStateAction->setData(QVariant::fromValue((int)Globals::InsertState));
    addInitStateAction->setData(QVariant::fromValue((int)Globals::InsertPseudoState));
    addTransitionAction->setData(QVariant::fromValue((int)Globals::InsertTransition));
    addSelfTransitionAction->setData(QVariant::fromValue((int)Globals::InsertLoopTransition));
    deleteItemAction->setData(QVariant::fromValue((int)Globals::DeleteItem));

    selectItemAction->setCheckable(true);
    addStateAction->setCheckable(true);
    addInitStateAction->setCheckable(true);
    addTransitionAction->setCheckable(true);
    addSelfTransitionAction->setCheckable(true);
    deleteItemAction->setCheckable(true);

    selectItemAction->setChecked(true);
    addStateAction->setChecked(false);
    addInitStateAction->setChecked(false);
    addTransitionAction->setChecked(false);
    addSelfTransitionAction->setChecked(false);
    deleteItemAction->setChecked(false);

    connect(diagramActions, SIGNAL(triggered(QAction*)), this, SLOT(editDiagram(QAction*)));
}

void MainWindow::updateActions()
{
    bool enabled = model != nullptr;
    saveFileAction->setEnabled(enabled);
    saveFileAsAction->setEnabled(enabled);
    checkDiagramAction->setEnabled(enabled && Globals::check_model);
    checkModelAction->setEnabled(enabled && Globals::check_model);
    checkModelWithStimuliAction->setEnabled(enabled && Globals::check_model);
    // dumpModelAction->setEnabled(enabled);
    renderDotAction->setEnabled(enabled);
    renderDotsAction->setEnabled(enabled);
    generateRfsmModelAction->setEnabled(enabled);
    generateRfsmTestbenchAction->setEnabled(enabled);
    generateCTaskAction->setEnabled(enabled);
    generateSystemCModelAction->setEnabled(enabled);
    generateSystemCTestbenchAction->setEnabled(enabled);
    generateVHDLModelAction->setEnabled(enabled);
    generateVHDLTestbenchAction->setEnabled(enabled);
    runSimulationAction->setEnabled(enabled);
    generateAnimationAction->setEnabled(enabled);
    addDiagramAction->setEnabled(enabled);
    duplDiagramAction->setEnabled(enabled);
    exportDiagramAction->setEnabled(enabled);
    exportModelAction->setEnabled(enabled);
    selectItemAction->setEnabled(enabled);
    addStateAction->setEnabled(enabled);
    addInitStateAction->setEnabled(enabled);
    addTransitionAction->setEnabled(enabled);
    addSelfTransitionAction->setEnabled(enabled);
    deleteItemAction->setEnabled(enabled);
}

// Menus

void MainWindow::createMenus()
{
    fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(newModelAction);
    fileMenu->addAction(openFileAction);
    recentFilesMenu = fileMenu->addMenu(tr("Open recent"));
    updateRecentFilesMenu();
    fileMenu->addAction(saveFileAction);
    fileMenu->addAction(saveFileAsAction);
    fileMenu->addAction(aboutAction);
    fileMenu->addAction(exitAction);

    editMenu = menuBar()->addMenu(tr("&Edit"));
    undoAction = editMenu->addAction(tr("Undo"), this, &MainWindow::undo);
    undoAction->setShortcut(QKeySequence::Undo);
    redoAction = editMenu->addAction(tr("Redo"), this, &MainWindow::redo);
    redoAction->setShortcut(QKeySequence::Redo);
    updateUndoActions();

    modelMenu = menuBar()->addMenu(tr("&Model"));
    modelMenu->addAction(addDiagramAction);
    modelMenu->addAction(duplDiagramAction);
    modelMenu->addAction(exportDiagramAction);
    modelMenu->addAction(exportModelAction);
    modelMenu->addAction(checkDiagramAction);
    modelMenu->addAction(checkModelAction);
    modelMenu->addAction(checkModelWithStimuliAction);
    // modelMenu->addAction(dumpModelAction); // For debug only

    compileMenu = menuBar()->addMenu(tr("&Compile"));
    compileMenu->addAction(renderDotAction);
    compileMenu->addAction(renderDotsAction);
    compileMenu->addSeparator();
    compileMenu->addAction(generateCTaskAction);
    compileMenu->addSeparator();
    compileMenu->addAction(generateSystemCModelAction);
    compileMenu->addAction(generateSystemCTestbenchAction);
    compileMenu->addSeparator();
    compileMenu->addAction(generateVHDLModelAction);
    compileMenu->addAction(generateVHDLTestbenchAction);
    compileMenu->addSeparator();
    compileMenu->addAction(generateRfsmModelAction);
    compileMenu->addAction(generateRfsmTestbenchAction);
    compileMenu->addSeparator();
    compileMenu->addAction(runSimulationAction);
    compileMenu->addAction(generateAnimationAction);

    viewMenu = menuBar()->addMenu(tr("&View"));

    configMenu = menuBar()->addMenu("&Configuration");
    configMenu->addAction(pathConfigAction);
    configMenu->addAction(compilerOptionsAction);
}

void MainWindow::createToolbar()
{
     QWidget *spacer1 = new QWidget(this);
     spacer1->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
     QWidget *spacer2 = new QWidget(this);
     spacer2->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

     editToolBar = addToolBar(tr("Edit diagram"));
     editToolBar->addWidget(spacer1);
     editToolBar->addAction(selectItemAction);
     editToolBar->addAction(addStateAction);
     editToolBar->addAction(addInitStateAction);
     editToolBar->addAction(addTransitionAction);
     editToolBar->addAction(addSelfTransitionAction);
     editToolBar->addAction(deleteItemAction);
     editToolBar->addWidget(spacer2);
}

// Dock for model IOs

// A scroll area for a dock window content, scrolling vertically only : it is as wide as the content
static QScrollArea *dockScrollArea(QWidget *content)
{
  QScrollArea *scroll = new QScrollArea();
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll->setWidget(content);
  int scrollBar = scroll->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
  scroll->setMinimumWidth(content->minimumSizeHint().width() + scrollBar);
  return scroll;
}

void MainWindow::createDockWindow(Model *model)
{
    if ( dock && diagram_dock ) {
      // The dock windows are kept (with their position and their current tab) : only their content is replaced
      if ( diagram_panel ) diagram_panel->setDiagram(nullptr);
      QWidget *old_model_content = dock->widget();
      QWidget *old_diagram_content = diagram_dock->widget();
      model_panel = new ModelProperties(model, nullptr);
      dock->setWidget(dockScrollArea(model_panel));
      diagram_panel = new DiagramPanel();
      diagram_dock->setWidget(dockScrollArea(diagram_panel));
      delete old_model_content;
      delete old_diagram_content;
      diagram_panel->setDiagram(currentDiagram());
      return;
      }
    if ( dock ) delete dock;

    dock = new QDockWidget(tr("Model"), this);
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    model_panel = new ModelProperties(model, nullptr); // Reparented by its scroll area
    dock->setWidget(dockScrollArea(model_panel));
    addDockWidget(Qt::RightDockWidgetArea, dock);
    viewMenu->addAction(dock->toggleViewAction());

    // The properties of the current diagram are shown in a second dock window, tabified with the first one
    if ( diagram_dock ) delete diagram_dock;
    diagram_dock = new QDockWidget(tr("Diagram"), this);
    diagram_dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    diagram_panel = new DiagramPanel();
    diagram_dock->setWidget(dockScrollArea(diagram_panel));
    addDockWidget(Qt::RightDockWidgetArea, diagram_dock);
    tabifyDockWidget(dock, diagram_dock);
    viewMenu->addAction(diagram_dock->toggleViewAction());
    dock->raise(); // The model IOs are shown first
    diagram_panel->setDiagram(currentDiagram());
}

void MainWindow::currentDiagramChanged(int index)
{
  if ( ! diagram_panel ) return;
  QGraphicsView *view = index >= 0 ? qobject_cast<QGraphicsView*>(diagrams->widget(index)) : nullptr;
  diagram_panel->setDiagram(view ? qobject_cast<Diagram*>(view->scene()) : nullptr);
}

void MainWindow::raiseDiagramPanel()
{
  if ( ! diagram_panel || ! diagram_dock ) return;
  diagram_panel->setDiagram(currentDiagram());
  diagram_dock->show();
  diagram_dock->raise();
}

void MainWindow::showDiagramProperties()
{
  raiseDiagramPanel();
  if ( diagram_panel ) diagram_panel->focusName();
}

void MainWindow::showDiagramContextMenu(QPoint screenPos)
{
  QPointer<Diagram> diagram = currentDiagram(); // The right-clicked diagram is the one shown
  if ( ! diagram ) return;
  raiseDiagramPanel();
  QMenu *menu = new QMenu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  QMenu *zoom = menu->addMenu("Zoom");
  int current = qRound(diagram->getView()->transform().m11() * 100);
  for ( int z: { 50, 75, 100, 125, 150 } ) {
    QAction *a = zoom->addAction(QString::number(z) + "%");
    a->setCheckable(true);
    a->setChecked(z == current);
    connect(a, &QAction::triggered, this, [diagram, z]() { if ( diagram ) diagram->setScale(z / 100.0); });
    }
  zoom->addSeparator();
  connect(zoom->addAction("Fit"), &QAction::triggered, this, [diagram]() {
    if ( diagram ) diagram->fitView(1.5); // Not above the largest listed scale
    });
  menu->addSeparator();
  connect(menu->addAction("New diagram"), &QAction::triggered, this, &MainWindow::newDiagram);
  connect(menu->addAction("Duplicate diagram"), &QAction::triggered, this, &MainWindow::duplicateDiagram);
  connect(menu->addAction("Export diagram as image..."), &QAction::triggered, this, &MainWindow::exportDiagram);
  connect(menu->addAction("Delete diagram"), &QAction::triggered, this, [this, diagram]() {
    if ( ! diagram ) return;
    int index = diagrams->indexOf(diagram->getView());
    if ( index >= 0 ) closeDiagram(index); // Asks for a confirmation
    });
  QAction *check = menu->addAction("Check diagram");
  check->setEnabled(checkDiagramAction->isEnabled());
  connect(check, &QAction::triggered, this, [this]() { checkDiagram(); });
  menu->popup(screenPos);
}

// File IO

void MainWindow::setUnsavedChanges(bool unsaved_changes)
{
    this->unsaved_changes = unsaved_changes;
    setWindowTitle(unsaved_changes ? title + " (Unsaved changes)" : title);
}

void MainWindow::beginUserOperation()
{
  // A name being edited in a field (an IO name for ex.) is only taken into account when the field loses focus
  // (editingFinished). Menu and toolbar actions do not take the focus : the pending edit is validated here, so
  // that the model is complete and consistent (transitions renamed with their triggering event, ...)
  if ( QWidget *w = QApplication::focusWidget() ) w->clearFocus();
  if ( Globals::compiler ) Globals::compiler->resetReports();
}

bool MainWindow::checkUnsavedChanges()
{
    beginUserOperation();
    if ( ! unsaved_changes ) return true;
    QMessageBox save_message;
    save_message.setText("Do you want to save your changes?");
    save_message.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    save_message.setDefaultButton(QMessageBox::Save);
    switch( save_message.exec() ) {
        case QMessageBox::Save: return save(); // Cancel the operation if the model could not be saved
        case QMessageBox::Discard: return true;
        default: return false; // Cancel
        }
}

void MainWindow::openFile()
{
    if ( ! checkUnsavedChanges() ) return;
    QString dir = Globals::compilerPaths->getPath("INITDIR"); // Read here since it may have been edited
    if ( dir.isEmpty() ) dir = Globals::initDir;
    QString fname = QFileDialog::getOpenFileName(this, "Open file", dir, "FSD file (*.fsd)");
    if ( fname.isEmpty() ) return;
    loadFile(fname);
}

bool MainWindow::loadFile(const QString &fname)
{
    Model *new_model = Model::readFromFile(fname);
    if ( new_model ) {
      qDebug() << "MainWindow::openFile: read model completed";
      new_model->dump();
      if ( diagram_panel ) diagram_panel->setDiagram(nullptr);
      {
        const QSignalBlocker blocker(diagrams); // The tabs of the deleted diagrams must not be shown in the diagram panel
        model.reset(new_model); // This also deletes the diagrams of the previous model
        closeDiagramTabs();
      }
      addDiagramTabs();
      createDockWindow(model.get());
      currentFileName = fname;
      setUnsavedChanges(false);
      updateActions();
      addRecentFile(fname);
      resetHistory();
      return true;
      }
    else {
      QMessageBox::warning(this, "Error", "Error when reading file " + fname);
      // Leave current model unchanged
      return false;
      }
}

bool MainWindow::checkDiagram()
{ 
  Q_ASSERT(model); 
  beginUserOperation();
  Diagram *diagram = currentDiagram();
  if ( ! diagram ) {
    QMessageBox::warning(this, "", "No diagram to check");
    return false;
    }
  qDebug() << "Checking diagram" << diagram->getName();
  return diagram->check();
}

bool MainWindow::checkModel()
{ 
  Q_ASSERT(model);
  beginUserOperation();
  bool r = Globals::check_model ? model->check(false) : true;
  qDebug() << "Checking model: " << r;
  return r;
}

bool MainWindow::checkModelWithStimuli()
{ 
  Q_ASSERT(model); 
  beginUserOperation();
  bool r = Globals::check_model ? model->check(true) : true;
  qDebug() << "Checking model with stimuli: " << r;
  return r;
}

void MainWindow::checkModelCmd() { if ( checkModel() ) checkWithCompiler(false); }

void MainWindow::checkModelWithStimuliCmd() { if ( checkModelWithStimuli() ) checkWithCompiler(true); }

// The fragments of the model (guards, actions, valuations) are checked one by one by the compiler server, which only
// knows the basic types of the IOs and variables (see Fragment::mapToJsonArray). The whole model is then compiled,
// without target (it is only checked, nothing is written) : this detects the other errors (mismatching sizes of
// ints, for ex.). The RFSM code is written in a temporary directory
bool MainWindow::checkWithCompiler(bool withTestbench)
{
  QTemporaryDir dir;
  if ( ! dir.isValid() ) return true;
  QString mainName = model->getName();
  if ( mainName.isEmpty() ) mainName = "main";
  QString fname = dir.filePath(mainName + ".fsm");
  if ( ! model->exportRfsm(fname, withTestbench) ) return false; // The user has been told why
  QStringList args = { "-main", mainName, "-target_dir", dir.path(), fname };
  Response r = Globals::compiler->compile(args);
  qDebug() << "Checking model with the compiler:" << r.toString();
  if ( r.kind() == Response::Kind::Compiled && r.result() ) return true;
  showCompileError("Error when checking model", r.message(), args, dir.path());
  return false;
}

void MainWindow::newModel()
{
  if ( ! checkUnsavedChanges() ) return;
  if ( diagram_panel ) diagram_panel->setDiagram(nullptr);
  {
    const QSignalBlocker blocker(diagrams); // The tabs of the deleted diagrams must not be shown in the diagram panel
    model = std::make_unique<Model>(); // This also deletes the diagrams of the previous model
    closeDiagramTabs();
  }
  createDockWindow(model.get());
  newDiagram();
  currentFileName.clear();
  setUnsavedChanges(false);
  updateActions();
  resetHistory();
}

bool MainWindow::saveToFile(QString fname)
{
  Q_ASSERT(model); 
  if ( ! model->saveToFile(fname) ) return false; // The user has already been warned
  logMessage("Saved file " + fname);
  setUnsavedChanges(false);
  recordSnapshot(); // Pending changes, if any
  savedSnapshot = historyIndex >= 0 ? history[historyIndex] : QString();
  return true;
}

// Undo / redo

static const int maxHistory = 100;

void MainWindow::resetHistory()
{
  snapshotPending = false;
  history.clear();
  historyIndex = -1;
  if ( model ) {
    history.append(model->toJsonString(true));
    historyIndex = 0;
    }
  savedSnapshot = historyIndex >= 0 ? history[0] : QString();
  updateUndoActions();
}

void MainWindow::recordSnapshot()
{
  snapshotPending = false;
  if ( ! model || restoring || historyIndex < 0 ) return;
  QString snapshot = model->toJsonString(true);
  if ( snapshot == history[historyIndex] ) return; // Nothing has actually changed
  while ( history.size() > historyIndex + 1 ) history.removeLast(); // The undone states can no longer be redone
  history.append(snapshot);
  while ( history.size() > maxHistory ) history.removeFirst();
  historyIndex = history.size() - 1;
  updateUndoActions();
}

void MainWindow::undo()
{
  beginUserOperation(); // Validates a pending edit (an IO name, for ex.)
  recordSnapshot(); // Pending changes, if any, are recorded first, so that they are undone
  if ( historyIndex <= 0 ) return;
  historyIndex--;
  restoreSnapshot(history[historyIndex]);
}

void MainWindow::redo()
{
  beginUserOperation();
  recordSnapshot(); // A pending change cancels the redo history
  if ( historyIndex < 0 || historyIndex >= history.size() - 1 ) return;
  historyIndex++;
  restoreSnapshot(history[historyIndex]);
}

// Replaces the model by the one described by [snapshot]. The views (current tab, zoom and scroll position of each
// diagram, identified by its name) are kept.
void MainWindow::restoreSnapshot(const QString &snapshot)
{
  Model *new_model;
  try {
    new_model = Model::fromJsonString(snapshot);
    }
  catch ( const std::exception &e ) { // Should not happen
    QMessageBox::warning(this, "Error", "Cannot restore the model: " + QString(e.what()));
    return;
    }
  restoring = true;
  struct ViewState { QTransform transform; int h, v; };
  QMap<QString,ViewState> views;
  for ( Diagram *d : model->getDiagrams() ) {
    QGraphicsView *view = d->getView();
    views.insert(d->getName(), { view->transform(), view->horizontalScrollBar()->value(), view->verticalScrollBar()->value() });
    }
  int current_index = diagrams->currentIndex();
  if ( diagram_panel ) diagram_panel->setDiagram(nullptr);
  {
    const QSignalBlocker blocker(diagrams); // The tabs of the deleted diagrams must not be shown in the diagram panel
    model.reset(new_model);
    closeDiagramTabs();
  }
  addDiagramTabs();
  if ( current_index >= 0 && current_index < diagrams->count() ) diagrams->setCurrentIndex(current_index);
  createDockWindow(model.get());
  // Once the new views have been laid out and centered (see addDiagramTab)
  QTimer::singleShot(0, this, [this, views]() {
    if ( ! model ) return;
    for ( Diagram *d : model->getDiagrams() ) {
      if ( ! views.contains(d->getName()) ) continue;
      const ViewState &vs = views.value(d->getName());
      QGraphicsView *view = d->getView();
      view->setTransform(vs.transform);
      view->horizontalScrollBar()->setValue(vs.h);
      view->verticalScrollBar()->setValue(vs.v);
      }
    });
  setUnsavedChanges(snapshot != savedSnapshot);
  updateActions();
  restoring = false;
  updateUndoActions();
}

void MainWindow::exportDiagram()
{
  Diagram *diagram = currentDiagram();
  if ( ! diagram ) return;
  // Default file name : <model file>_<diagram>.png, next to the model file
  QString dir = currentFileName.isEmpty() ? Globals::initDir : QFileInfo(currentFileName).absolutePath();
  QString base = currentFileName.isEmpty() ? diagram->getName() : QFileInfo(currentFileName).completeBaseName() + "_" + diagram->getName();
  const QString pngFilter = "PNG image (*.png)", pdfFilter = "PDF document (*.pdf)";
  QString filter = pngFilter;
  QString fname = QFileDialog::getSaveFileName(this, "Export diagram " + diagram->getName(), dir + "/" + base + ".png",
                                               pngFilter + ";;" + pdfFilter, &filter);
  if ( fname.isEmpty() ) return;
  if ( QFileInfo(fname).suffix().isEmpty() ) fname += filter == pdfFilter ? ".pdf" : ".png";
  QString error;
  if ( diagram->exportImage(fname, &error) )
    logMessage("Exported diagram " + diagram->getName() + " to " + fname);
  else
    QMessageBox::warning(this, "Export diagram", error);
}

void MainWindow::exportModel()
{
  if ( ! model || model->getDiagrams().isEmpty() ) return;
  // The kind of export (a file per diagram, or a single file) and the format are chosen first
  QDialog dialog(this);
  dialog.setWindowTitle("Export model as images");
  QRadioButton *perDiagram = new QRadioButton("One file per diagram (<name>_<diagram>.<format>)");
  QRadioButton *single = new QRadioButton("A single file with all the diagrams, side by side");
  perDiagram->setChecked(true);
  QCheckBox *localVars = new QCheckBox("Show the local variables of each diagram");
  QCheckBox *globalVars = new QCheckBox("Show the global variables of the model");
  for ( QCheckBox *b: { localVars, globalVars } ) b->setEnabled(false); // Only for a single file
  connect(single, &QRadioButton::toggled, &dialog, [=](bool on) { localVars->setEnabled(on); globalVars->setEnabled(on); });
  QComboBox *format = new QComboBox();
  format->addItems({ "PNG", "PDF" });
  QFormLayout *form = new QFormLayout();
  form->addRow("Format", format);
  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QVBoxLayout *layout = new QVBoxLayout(&dialog);
  layout->addWidget(perDiagram);
  layout->addWidget(single);
  QVBoxLayout *varsLayout = new QVBoxLayout();
  varsLayout->setContentsMargins(24, 0, 0, 0); // Indented under their radio button
  varsLayout->addWidget(localVars);
  varsLayout->addWidget(globalVars);
  layout->addLayout(varsLayout);
  layout->addLayout(form);
  layout->addWidget(buttons);
  if ( dialog.exec() != QDialog::Accepted ) return;
  QString suffix = format->currentText().toLower();
  QString filter = format->currentText() + (suffix == "png" ? " image (*.png)" : " document (*.pdf)");

  // Default file name : <model file>.<format>, next to the model file
  QString dir = currentFileName.isEmpty() ? Globals::initDir : QFileInfo(currentFileName).absolutePath();
  QString base = ! currentFileName.isEmpty() ? QFileInfo(currentFileName).completeBaseName()
                 : ! model->getName().isEmpty() ? model->getName() : QString("model");
  QString title = perDiagram->isChecked() ? "Export model : name of the files (completed with the diagram names)"
                                          : "Export model";
  // For a file per diagram, the name returned is not a file to be written (the files replaced are listed below)
  QFileDialog::Options options = perDiagram->isChecked() ? QFileDialog::DontConfirmOverwrite : QFileDialog::Options();
  QString fname = QFileDialog::getSaveFileName(this, title, dir + "/" + base + "." + suffix, filter, nullptr, options);
  if ( fname.isEmpty() ) return;
  if ( QFileInfo(fname).suffix().toLower() != suffix ) fname += "." + suffix;

  QString error;
  if ( single->isChecked() ) {
    if ( Diagram::exportImages(model->getDiagrams(), fname, globalVars->isChecked() ? &model->globalVars() : nullptr,
                               localVars->isChecked(), &error) )
      logMessage("Exported model to " + fname);
    else
      QMessageBox::warning(this, "Export model", error);
    return;
    }
  // One file per diagram
  QString stem = QFileInfo(fname).absolutePath() + "/" + QFileInfo(fname).completeBaseName();
  QStringList existing;
  for ( Diagram *d: model->getDiagrams() ) {
    QString f = stem + "_" + d->getName() + "." + suffix;
    if ( QFileInfo::exists(f) ) existing << QFileInfo(f).fileName();
    }
  if ( ! existing.isEmpty()
       && QMessageBox::question(this, "Export model", "The following files will be replaced :\n" + existing.join("\n")
                                + "\n\nContinue ?") != QMessageBox::Yes )
    return;
  QStringList written, errors;
  for ( Diagram *d: model->getDiagrams() ) {
    QString f = stem + "_" + d->getName() + "." + suffix;
    if ( d->exportImage(f, &error) ) written << QFileInfo(f).fileName();
    else errors << d->getName() + " : " + error;
    }
  if ( ! written.isEmpty() ) logMessage("Exported model to " + written.join(", "));
  if ( ! errors.isEmpty() )
    QMessageBox::warning(this, "Export model", "Some diagrams were not exported :\n" + errors.join("\n"));
}

void MainWindow::updateUndoActions()
{
  undoAction->setEnabled(historyIndex > 0);
  redoAction->setEnabled(historyIndex >= 0 && historyIndex < history.size() - 1);
}

bool MainWindow::save()
{
  beginUserOperation();
  if ( currentFileName.isEmpty() ) return saveAs();
  else return saveToFile(currentFileName);
}

bool MainWindow::saveAs()
{
  beginUserOperation();
  QString fname = QFileDialog::getSaveFileName( this, "Save to file", "", "FSM file (*.fsd)");
  if ( fname.isEmpty() ) return false;
  if ( ! saveToFile(fname) ) return false;
  currentFileName = fname;
  addRecentFile(fname);
  return true;
}

// Recent files (File/Open recent menu), kept in the application settings file

static const int maxRecentFiles = 10;

QStringList MainWindow::recentFiles() const
{
  QSettings settings(AppFiles::settingsFile(), QSettings::IniFormat);
  return settings.value("recentFiles").toStringList();
}

void MainWindow::setRecentFiles(const QStringList &files)
{
  QSettings settings(AppFiles::settingsFile(), QSettings::IniFormat);
  settings.setValue("recentFiles", files);
  updateRecentFilesMenu();
}

void MainWindow::addRecentFile(const QString &fname)
{
  QString path = QFileInfo(fname).absoluteFilePath();
  QStringList files = recentFiles();
  files.removeAll(path);
  files.prepend(path);
  while ( files.size() > maxRecentFiles ) files.removeLast();
  setRecentFiles(files);
}

void MainWindow::updateRecentFilesMenu()
{
  if ( ! recentFilesMenu ) return;
  recentFilesMenu->clear();
  QStringList files = recentFiles();
  for ( const QString &path : files ) {
    QFileInfo fi(path);
    QAction *action = recentFilesMenu->addAction(fi.fileName() + "  (" + QDir::toNativeSeparators(fi.absolutePath()) + ")");
    connect(action, &QAction::triggered, this, [this, path]() { openRecentFile(path); });
    }
  if ( ! files.isEmpty() ) {
    recentFilesMenu->addSeparator();
    connect(recentFilesMenu->addAction(tr("Clear menu")), &QAction::triggered, this, [this]() {
      setRecentFiles(QStringList());
      });
    }
  recentFilesMenu->setEnabled(! files.isEmpty());
}

void MainWindow::openRecentFile(const QString &fname)
{
  if ( ! checkUnsavedChanges() ) return;
  if ( ! QFileInfo::exists(fname) ) {
    QMessageBox::warning(this, "Error", "File " + fname + " does not exist anymore. It is removed from the list");
    QStringList files = recentFiles();
    files.removeAll(fname);
    setRecentFiles(files);
    return;
    }
  loadFile(fname);
}

void MainWindow::selectMode()
{
  selectItemAction->trigger(); // Also sets Globals::mode (see editDiagram)
  updateCursor();
}

// Model and diagram editing

void MainWindow::addDiagramTab(Diagram* diagram)
{
  Q_ASSERT(model);
  QGraphicsView* view = diagram->getView();
  QString name = diagram->getName();
  int index = diagrams->addTab(view, name);
  diagrams->setCurrentIndex(index);
  // Centered once the view has been laid out (its size is needed)
  QTimer::singleShot(0, diagram, [diagram]() { diagram->centerView(); });
  qDebug() << "MainWindow::addDiagramTab: view=" << view;
  setUnsavedChanges(true);
}

void MainWindow::newDiagram()
{
  Q_ASSERT(model); 
  QString name = model->freshDiagramName();
  Diagram *diagram = new Diagram(model.get(), name);
  model->addDiagram(diagram);
  addDiagramTab(diagram);
  modelModified(); // Also records an undo snapshot
}

void MainWindow::duplicateDiagram()
{
  Q_ASSERT(model); 
  Diagram *diagram = currentDiagram();
  if ( ! diagram ) return; // No diagram to duplicate
  Diagram *diagram2 = diagram->duplicate();
  model->addDiagram(diagram2);
  addDiagramTab(diagram2);
  diagram2->edit();
  modelModified();
}

void MainWindow::editDiagram(QAction *action)
{
  Globals::mode = static_cast<Globals::Mode>(action->data().value<int>());
}

// Generating result files

QString MainWindow::getCurrentFileName()
{
  // The generated files are named after the model file : a model which has never been saved must be saved first
  if ( currentFileName.isEmpty() ) {
    QMessageBox::information(this, "", "Please save the model before compiling it");
    if ( ! saveAs() ) return ""; // Cancelled or failed
    }
  return currentFileName;
}

QString changeSuffix(QString fname, QString suffix)
{
  QFileInfo f(fname);
  return f.path() + "/" + f.completeBaseName() + suffix;
}

QString removeSuffix(QString fname)
{
  QFileInfo f(fname);
  return f.path() + "/" + f.completeBaseName();
}

// Path of the external program set for [toolName] in the configuration, if it can be found (either as an
// executable file or in the PATH). Empty otherwise, in particular if no path is set (the program is then
// considered as unavailable)
QString MainWindow::findProgram(const QString &toolName) const
{
  QString program = Globals::compilerPaths->getPath(toolName).trimmed();
  if ( program.isEmpty() ) return QString();
  QFileInfo fi(program);
  if ( fi.isAbsolute() ) return fi.isFile() && fi.isExecutable() ? program : QString();
  return QStandardPaths::findExecutable(program);
}

bool MainWindow::checkDotProgram()
{
  if ( ! findProgram("DOTPROGRAM").isEmpty() ) return true;
  QString path = Globals::compilerPaths->getPath("DOTPROGRAM").trimmed();
  QMessageBox box(QMessageBox::Information, "DOT representation",
                  "The DOT program (Graphviz), needed to display the DOT representation, "
                  + (path.isEmpty() ? QString("is not set") : "cannot be found (" + path + ")") + ".\n\n"
                  "Install Graphviz and set the path of its dot program with Configuration > Compiler and tools, "
                  "or export the current diagram as an image (PNG or PDF), which does not require Graphviz.",
                  QMessageBox::Cancel, this);
  QPushButton *export_button = box.addButton("Export diagram as image...", QMessageBox::AcceptRole);
  box.exec();
  if ( box.clickedButton() == export_button ) exportDiagram();
  return false;
}

void MainWindow::renderDots()
{
    Q_ASSERT(model); 
    beginUserOperation();
    if ( ! checkDotProgram() ) return;
    QString sFname = getCurrentFileName();
    qDebug() << "renderDots" << sFname;
    if ( sFname.isEmpty() ) return;
    QString basename = removeSuffix(sFname);
    QStringList opts = Globals::compilerOptions->getOptions("dot");
    QStringList rfnames = model->exportDots(basename,opts);
    for ( QString rfname: rfnames ) {
      logMessage("Wrote file " + rfname);
      openResultFile(rfname);
      }
}

void MainWindow::renderDot()
{
    Q_ASSERT(model); 
    beginUserOperation();
    if ( ! checkDotProgram() ) return;
    QString sFname = getCurrentFileName();
    if ( sFname.isEmpty() ) return;
    QString rFname = changeSuffix(sFname, ".dot");
    QStringList opts = Globals::compilerOptions->getOptions("dot");
    model->exportDot(rFname, opts);
    logMessage("Wrote file " + rFname);
    openResultFile(rFname);
}

QString MainWindow::generateRfsm(bool withTestbench ) // TODO : factorize
{
  Q_ASSERT(model); 
  beginUserOperation();
  if ( Globals::check_model ) {
    if ( withTestbench && ! checkModelWithStimuli() ) return "";
    if ( ! withTestbench && ! checkModel() ) return "";
    }
  QString sFname = getCurrentFileName();
  if ( sFname.isEmpty() ) return "";
  QString rFname = changeSuffix(sFname, ".fsm");
  if ( ! model->exportRfsm(rFname, withTestbench) ) return ""; // The user has been told why
  return rFname;
}

void MainWindow::generateRfsmModel()
{
  Q_ASSERT(model); 
  QString rFname = generateRfsm(false);
  if ( ! rFname.isEmpty() ) {
    logMessage("Wrote file " + rFname);
    openResultFile(rFname);
    }
}

void MainWindow::generateRfsmTestbench()
{
  Q_ASSERT(model); 
  QString rFname = generateRfsm(true);
  if ( ! rFname.isEmpty() ) {
    logMessage("Wrote file " + rFname);
    openResultFile(rFname);
    }
}

// Diagrams

Diagram* MainWindow::diagramOf(int index)
{
  QGraphicsView *view = qobject_cast<QGraphicsView*>(diagrams->widget(index));
  Q_ASSERT(view);
  //Diagram* diagram = viewToDiagram.value(view);
  Diagram* diagram = qobject_cast<Diagram*>(view->scene());
  Q_ASSERT(diagram);
  return diagram;
}

void MainWindow::addDiagramTabs()
{
  Q_ASSERT(model);
  for ( Diagram* diagram: model->getDiagrams() )
    addDiagramTab(diagram);
}

void MainWindow::closeDiagram(int index, bool confirm)
{
  Q_ASSERT(model);
  QGraphicsView *view = qobject_cast<QGraphicsView*>(diagrams->widget(index));
  Q_ASSERT(view);
  qDebug() << "Closing diagram tab" << index << "/" << diagrams->count();
  Diagram *diagram = qobject_cast<Diagram*>(view->scene());
  Q_ASSERT(diagram);
  if ( confirm ) {
    QMessageBox save_message;
    save_message.setText("Do you really want to close this tab ? This will remove the corresponding diagram from the model.");
    save_message.setStandardButtons(QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    save_message.setDefaultButton(QMessageBox::No);
    if ( save_message.exec() != QMessageBox::Yes ) return;
    }
  qDebug() << "Removing diagram" << diagram->getName();
  diagrams->removeTab(index);
  model->removeDiagram(diagram);
  delete diagram; // removeTab does _not_ delete the tabbed widget
  modelModified();
}

void MainWindow::closeDiagramTabs() // Note: this does _not_ delete the displayed diagram !
{
  while ( diagrams->count() > 0 )
    diagrams->removeTab(diagrams->currentIndex());
}

// Popup windows (DOT rendering and generated code)

void MainWindow::openTextFiles(QString title, QStringList fnames)
{
  foreach ( QString fname, fnames ) {
    QFile file(fname);
    if ( ! file.open(QIODevice::ReadOnly | QIODevice::Text) ) {
      QMessageBox::warning(this,"Error:","cannot open file:\n"+fname);
      return;
      }
    }
  TextsViewer *viewer = new TextsViewer(title, fnames,this);
  viewer->show();
}

void MainWindow::openTextFile(QString fname)
{
  QFile file(fname);
  if ( ! file.open(QIODevice::ReadOnly | QIODevice::Text) ) {
    QMessageBox::warning(this,"Error:","cannot open file:\n"+fname);
    return;
    }
  TextViewer *viewer = new TextViewer(fname, this);
  viewer->show();
}

void MainWindow::openImageFile(QString fname)
{
  QFile file(fname);
  if ( ! file.open(QIODevice::ReadOnly | QIODevice::Text) ) {
    QMessageBox::warning(this,"Error:","cannot open file:\n"+fname);
    return;
    }
  ImageViewer *viewer = new ImageViewer(fname, this);
  viewer->show();
}

void MainWindow::openResultFile(QString fname)
{
  QFileInfo f(fname);
  QString wDir = f.canonicalPath();
  qDebug() << "Displaying file : " << fname;
  QStringList genOpts = Globals::compilerOptions->getOptions("general");
  QStringList args = { fname };
  if ( f.suffix() == "dot" ) {
    if ( dotTransform(f, wDir) )
      openImageFile(changeSuffix(fname, ".gif"));
    }
  else if ( f.suffix() == "vcd" ) {
    // Simulation results are shown by the built-in viewer, unless an external one (gtkwave) is asked for
    bool external = Globals::compilerOptions->getOptions("sim").contains("-vcd_external_viewer");
    if ( external && findProgram("VCDVIEWER").isEmpty() ) {
      QMessageBox::information(this, "Simulation results",
        "The external VCD viewer (" + Globals::compilerPaths->getPath("VCDVIEWER") + ") cannot be found. "
        "The results are shown by the built-in viewer.\n\n"
        "Set the path of the external viewer with Configuration > Compiler and tools, or uncheck the "
        "-vcd_external_viewer option (Configuration > Compiler options, Sim tab).");
      external = false;
      }
    if ( external ) {
      QString gFile = changeSuffix(fname, ".gtkw");
      QFile gf(gFile);
      if ( gf.exists() ) args << gFile;
      customView("VCDVIEWER", args, wDir, true);
      }
    else
      VcdViewer::open(fname, this, unsignedSignals());
    }
  else {
    openTextFile(fname);
    }
}

void MainWindow::openResultFiles(QString title, QStringList fnames)
{
  openTextFiles(title, fnames); // TO FIX : also handle multi-dot !
}

void MainWindow::customView(QString toolName, QStringList args, QString wDir, bool detach)
{
   QString cmd = Globals::compilerPaths->getPath(toolName);
   if ( cmd.isNull() || cmd.isEmpty() ) {
     QMessageBox::warning(this, "", "No path specified for " + toolName);
     return;
     }
  QStringList genOpts = Globals::compilerOptions->getOptions("general");
  if ( ! Globals::executor->execute(wDir, cmd, args, detach) ) {
    QMessageBox::warning(this, "", "Failed to launch external program " + toolName + " (" + cmd + ")");
     }
}

bool MainWindow::isMainFile(QString fname) {
  QString mainName = model->getName();
  if ( mainName.isEmpty() ) mainName = "main";
  mainName += ".cpp";
  QFileInfo f(fname);
  return f.fileName() == mainName;
}

void MainWindow::generate(QString target, bool withTestbench)
{
  bool ok;
  QStringList resFiles = runCompiler(target, withTestbench, &ok);
  if ( ! ok ) return;
  QString title = target.toUpper();
  if ( ! withTestbench && target == "systemc" )
    resFiles.removeIf([this](QString fname) { return this->isMainFile(fname); });
  switch ( resFiles.size() ) {
    case 0: break;
    case 1: openResultFile(resFiles.first()); break;
    default: openResultFiles(title,resFiles); break;
    }
}

// Compiles the model for [target] and returns the generated files ([ok] is false, after telling the user why, if
// the compilation failed)
QStringList MainWindow::runCompiler(QString target, bool withTestbench, bool *ok)
{
  Q_ASSERT(model);
  *ok = false;
  QString fname = generateRfsm(withTestbench);
  QFileInfo fi(fname);
  if ( fname.isEmpty() ) return QStringList();
  QString wDir = fi.path();
  qDebug() << "Generating compilation files in" << wDir;
  QStringList genOpts = Globals::compilerOptions->getOptions("general");
  QString targetDir = wDir;
  if ( target != "sim" && genOpts.contains("-target_dirs") ) {
    targetDir = target;
    QString targetPath = wDir + "/" + target; // TO FIX : do not use raw, OS-dependent "/" in file path
    genOpts.removeOne("-target_dirs");
    QDir dir(targetPath);
    if ( ! dir.exists() ) {
      qDebug() << "Creating directory " << targetPath;
      QDir().mkdir(targetPath);
      }
    }
  QStringList targetOpts = Globals::compilerOptions->getOptions(target);
  for ( const QString &opt : Globals::guiOnlyOpts ) { // These options are not understood by the compiler
    genOpts.removeAll(opt);
    targetOpts.removeAll(opt);
    }
  QString mainName = model->getName();
  if ( mainName.isEmpty() ) mainName = "main";
  QStringList args =
    QStringList()
    << "-" + target
    << "-main" << mainName
    << "-target_dir" << targetDir
    << genOpts
    << targetOpts;
  if ( target == "ctask" || target == "systemc" ) args << "-show_models";
  args << fi.filePath();
  Response r = Globals::compiler->compile(args);
  qDebug() << "compile result =" << r.toString();
  if ( r.kind() == Response::Kind::Compiled ) {
    if ( r.result() == true ) {
      QStringList resFiles = r.files();
      qDebug() << "Generated files=" << resFiles;
      logMessage("Generated file(s) : " + resFiles.join(", "));
      *ok = true;
      return resFiles;
      }
    else { // Compilation failed
      QString errMsg = r.message();
      qDebug() << "Compilation failed: " << errMsg;
      showCompileError("Error when compiling model", errMsg, args, wDir);
      }
    }
  else {
    qDebug() << "Wrong response to compile request: " << r.message();
    showCompileError("Compilation failed", r.message(), args, wDir);
    }
  return QStringList();
}

// The compiler server only reports the exception raised by a failed compilation (for ex.
// "Std.Typing.Type_conflict(_,_,_)"), without its location. The compiler is then run from the command line, with
// the same arguments, to get its detailed message, which looks like
//   File "mul8.fsm", line 12, characters 46-49:
//   >  | Idle -> Compute on h when start=1 with a:=n1, ...
//   >                                          ^^^
//   TyPing error: cannot unify types int<16> and int<8>
// The RFSM code being unknown to the user, this message is rewritten using the items of the model : the diagram,
// the transition and its guard or action containing the error (found from the location in the RFSM file [rfsmFile]),
// followed by the explanation only. Returns an empty string if there is no such message
static QString modelLocatedError(const QString &message, const QString &rfsmFile)
{
  QStringList lines = message.split('\n');
  static const QRegularExpression locRe("^File \"[^\"]*\", line (\\d+), characters (\\d+)-(\\d+)");
  QRegularExpressionMatch m = locRe.match(lines.value(0));
  QStringList explanation;
  for ( int i = 1; i < lines.size(); i++ )
    if ( ! lines[i].startsWith(">") ) explanation << lines[i].trimmed();
  QString text = explanation.join("\n").replace("TyPing", "Typing");
  if ( text.isEmpty() ) return QString();
  if ( ! m.hasMatch() ) return text;
  int lineNo = m.captured(1).toInt(), start = m.captured(2).toInt();
  QFile file(rfsmFile);
  if ( ! file.open(QIODevice::ReadOnly | QIODevice::Text) ) return text;
  QStringList code = QString::fromUtf8(file.readAll()).split('\n');
  if ( lineNo < 1 || lineNo > code.size() ) return text;
  QString line = code[lineNo-1];
  QString diagram; // The model (diagram) containing the line
  static const QRegularExpression modelRe("^\\s*fsm\\s+model\\s+(\\w+)");
  for ( int i = lineNo - 1; i >= 0 && diagram.isEmpty(); i-- ) {
    QRegularExpressionMatch mm = modelRe.match(code[i]);
    if ( mm.hasMatch() ) diagram = mm.captured(1);
    if ( i < lineNo - 1 && code[i].trimmed() == "}" ) break; // Outside of a model (declarations of the IOs, ...)
    }
  if ( diagram.isEmpty() ) return text;
  QString where = "Diagram " + diagram;
  static const QRegularExpression transRe("^\\s*[|!]\\s*(\\w*)\\s*->\\s*(\\w+)");
  QRegularExpressionMatch tm = transRe.match(line);
  if ( tm.hasMatch() ) {
    where += tm.captured(1).isEmpty() ? ", initial transition" : ", transition " + tm.captured(1) + " -> " + tm.captured(2);
    // The guard or action containing the error : delimited by the keywords and the commas separating the actions
    int with = line.indexOf(" with "), when = line.indexOf(" when ");
    QString kind;
    int from = -1;
    if ( with >= 0 && start >= with + 6 ) { kind = "action"; from = with + 6; }
    else if ( when >= 0 && start >= when + 6 ) { kind = "guard"; from = when + 6; }
    if ( from >= 0 ) {
      int left = std::max(from, int(line.lastIndexOf(',', start - 1)) + 1);
      int right = kind == "guard" && with >= 0 ? with : line.length();
      if ( kind == "action" ) { int comma = line.indexOf(',', start); if ( comma >= 0 ) right = comma; }
      QString fragment = line.mid(left, right - left).trimmed();
      if ( fragment.endsWith(';') ) fragment.chop(1);
      if ( ! fragment.isEmpty() ) where += ", " + kind + " " + fragment.trimmed();
      }
    }
  return where + " :\n" + text;
}

QString MainWindow::detailedCompileError(const QStringList &args, const QString &wDir)
{
  QString compiler = Globals::compilerPaths->getPath("COMPILER");
  if ( compiler.isEmpty() ) return QString();
  QProcess proc;
  proc.setWorkingDirectory(wDir);
  proc.setProcessChannelMode(QProcess::MergedChannels);
  proc.start(compiler, args);
  if ( ! proc.waitForStarted() ) return QString();
  if ( ! proc.waitForFinished(10000) ) { proc.kill(); proc.waitForFinished(); return QString(); }
  QString out = QString::fromUtf8(proc.readAll());
  int i = out.indexOf("File \""); // Location of the error, followed by the faulty line and the message
  if ( i < 0 ) { // Error without location : the lines following the banner, except the reports of written files
    int banner = out.lastIndexOf("-----\n");
    QStringList lines;
    for ( const QString &line: out.mid(banner < 0 ? 0 : banner + 6).split('\n') )
      if ( ! line.trimmed().isEmpty() && ! line.startsWith("Wrote") ) lines << line.trimmed();
    return lines.join("\n").replace("TyPing", "Typing");
    }
  QString rfsmFile = args.isEmpty() ? QString() : QDir(wDir).absoluteFilePath(args.last());
  return modelLocatedError(out.mid(i).trimmed(), rfsmFile);
}

void MainWindow::showCompileError(const QString &title, const QString &message, const QStringList &args,
                                  const QString &wDir)
{
  QString details = detailedCompileError(args, wDir);
  if ( details.isEmpty() ) {
    QMessageBox::warning(this, "", title + "\n" + message);
    return;
    }
  logMessage(title + ":\n" + details);
  QMessageBox::warning(this, "", title + "\n\n" + details);
}

void MainWindow::generateCTask() { generate("ctask", false); }

void MainWindow::generateSystemCModel() { generate("systemc", false); }
void MainWindow::generateSystemCTestbench() { generate("systemc", true); }

void MainWindow::generateVHDLModel() { generate("vhdl", false); }
void MainWindow::generateVHDLTestbench() { generate("vhdl", true); }

void MainWindow::runSimulation() { generate("sim", true); }

// Names, in the simulation results, of the signals having a sized int type (unsigned) : the IOs and global
// variables of the model, and the local variables of the diagrams (prefixed by the name of the diagram)
QSet<QString> MainWindow::unsignedSignals() const
{
  QSet<QString> r;
  if ( ! model ) return r;
  for ( Iov *io: model->inputs() + model->outputs() + model->globalVars() )
    if ( io->isUnsigned() ) r.insert(io->name);
  for ( Diagram *d: model->getDiagrams() )
    for ( Iov *v: d->getVars() )
      if ( v->isUnsigned() ) r.insert(d->getName() + "." + v->name);
  return r;
}

// Simulates the model and writes an animation of the results (HTML page, see animation.h), opened in the browser
void MainWindow::generateAnimation()
{
  bool ok;
  QStringList resFiles = runCompiler("sim", true, &ok);
  if ( ! ok ) return;
  QString vcdFile;
  for ( const QString &f: resFiles )
    if ( QFileInfo(f).suffix() == "vcd" ) vcdFile = f;
  if ( vcdFile.isEmpty() ) {
    QMessageBox::warning(this, "Animation", "The simulation did not produce any result (.vcd) file");
    return;
    }
  QString htmlFile = changeSuffix(vcdFile, ".html");
  QString error;
  if ( ! Animation::write(model->getDiagrams(), model->getName(), vcdFile, htmlFile, unsignedSignals(), &error) ) {
    QMessageBox::warning(this, "Animation", error);
    return;
    }
  logMessage("Wrote file " + htmlFile);
  if ( ! QDesktopServices::openUrl(QUrl::fromLocalFile(htmlFile)) )
    QMessageBox::information(this, "Animation", "The animation has been written in " + htmlFile
                             + ". Open this file with a web browser.");
}

bool MainWindow::dotTransform(QFileInfo f, QString wDir)
{
  QString dotProgram = findProgram("DOTPROGRAM");
  if ( dotProgram.isEmpty() ) {
    QMessageBox::warning(this, "", "The DOT program cannot be found. Set its path with Configuration > Compiler and tools");
    return false;
    }
  QString srcFile = f.filePath();
  QString dstFile = changeSuffix(srcFile, ".gif");
  QString wdir = f.canonicalPath();
  QStringList args = { "-Tgif",  "-o", dstFile, srcFile };
  if ( Globals::executor->execute(wDir, dotProgram, args) )
    return true;
  else {
    QMessageBox::warning(this, "", "Failed to run DOT program");
    return false;
    }
}

// Dynamic cursor handling

void MainWindow::initCursors()
{
  default_cursor = Qt::ArrowCursor;
  // The hot spot (the point actually clicked) is placed where the user aims : the center of the image (32x32),
  // except for the initial state, whose image shows the pseudo-state (disk) in its upper left corner.
  // (With a (0,0) hot spot, the click was taken ~16 pixels up-left of the delete cross, for ex.)
  cursors[Globals::InsertState] = QCursor(QPixmap(":cursors/state.png"),16,16);
  cursors[Globals::InsertPseudoState] = QCursor(QPixmap(":cursors/initstate.png"),7,7);
  cursors[Globals::InsertTransition] = QCursor(QPixmap(":cursors/transition.png"),16,16);
  cursors[Globals::InsertLoopTransition] = QCursor(QPixmap(":cursors/loop.png"),16,16);
  cursors[Globals::DeleteItem] = QCursor(QPixmap(":cursors/delete.png"),16,16);
}

void MainWindow::updateCursor()
{
  QCursor cursor = cursors.contains(Globals::mode) ? cursors.value(Globals::mode) : default_cursor;
  setCursor(cursor);
  // setCursor(Qt::PointingHandCursor);
}

void MainWindow::resetCursor()
{
  setCursor(default_cursor);
  //setCursor(Qt::PointingHandCursor);
}

// Configuration

void MainWindow::setCompilerPaths()
{
  Globals::compilerPaths->edit(this);
}

void MainWindow::setCompilerOptions()
{
  Globals::compilerOptions->edit(this);
  QStringList opts = Globals::compilerOptions->getOptions("general");
  Globals::check_model = ! opts.contains("-no_model_check");
  updateActions(); 
}

// Logging 

void MainWindow::logMessage(QString msg)
{
  statusBar->showMessage(msg);
}

void MainWindow::dumpModel(void) // For debug only
{
  Q_ASSERT(model);
  model->dump(); 
}

void MainWindow::serverError(QString error)
{
  QMessageBox::critical(this, "Compiler", error); 
}

void MainWindow::checkCompilerVersion()
{
  Response r = Globals::compiler->getVersion();
  if ( r.kind() == Response::Kind::Version ) {
    QString v = r.version();
    qDebug() << "Compiler version=" << v;
    QVersionNumber mv = Compiler::minimalVersion();
    if ( QVersionNumber::fromString(v) < mv ) {
      QMessageBox::critical(this, "Compiler", "Invalid RFSM compiler version (" + v + ") (must be >= " + mv.toString() + ")"); 
      Globals::compiler->stopServer(); // exit() does not run the destructors
      exit(1);
      }
    }
  else {
    if ( Globals::compiler->serverAvailable() ) // Otherwise, the user has already been told (see serverError)
      QMessageBox::critical(this, "Compiler", "Cannot retrieve compiler version");
    Globals::compiler->stopServer(); // exit() does not run the destructors
    exit(1);
  }
}

// Bye

void MainWindow::quit()
{
    close(); // Unsaved changes are checked by closeEvent
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // Called when quitting from the menu, closing the window or quitting the application (Cmd-Q on macOS)
    if ( checkUnsavedChanges() )
      event->accept();
    else
      event->ignore();
}
