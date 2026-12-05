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

#include "globals.h"
#include "state.h"
#include "modelProperties.h"
#include "diagramPanel.h"
#include "model.h"
#include "compiler.h"

#include <QMainWindow>
#include <memory>
#include <QFileInfo>
#include <QFrame>
#include <QStatusBar>
#include <QDockWidget>

QT_BEGIN_NAMESPACE
class QAction;
class QToolBox;
class QSpinBox;
class QComboBox;
class QFontComboBox;
class QButtonGroup;
class QLineEdit;
class QDockWidget;
//class QGraphicsTextItem;
//class QFont;
class QToolButton;
class QAbstractButton;
class QTabWidget;
class QActionGroup;
class TextViewer;
class ImageViewer;
class CompilerPaths;
class CompilerOptions;
class CommandExec;
class Compiler;
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
   MainWindow();
  ~MainWindow();

  Model *getModel() { return model.get(); }
  QTabWidget *getDiagrams() { return diagrams; }

protected:
  void closeEvent(QCloseEvent *event) override;

public slots:
    void modelModified();
private slots:
    bool save();   // Returns false if the model has not been saved (cancelled or failed)
    bool saveAs(); // Idem
    void openFile();
    void openRecentFile(const QString &fname);
    void selectMode(); // Back to the SelectItem editing mode ([Escape] in a diagram)
    void undo();
    void exportDiagram(); // Exports the current diagram as an image (PNG or PDF)
    void exportModel();   // Exports all the diagrams, in a file per diagram or in a single file (PNG or PDF)
    void redo();
    void newModel();
    Diagram* diagramOf(int index);
    void editDiagram(QAction *);    
    void addDiagramTab(Diagram* diagram);
    void newDiagram();
    void duplicateDiagram();
    void quit();
    void about();
    bool checkDiagram();
    bool checkModel();
    bool checkModelWithStimuli();
    void checkModelCmd();             // Check model / Check model and stimuli actions : the checks above, followed
    void checkModelWithStimuliCmd();  // by a compilation of the whole model (see checkWithCompiler)
    void renderDots();
    void renderDot();
    void generateRfsmModel();
    void generateRfsmTestbench();
    void generateCTask();
    void generateSystemCModel();
    void generateSystemCTestbench();
    void generateVHDLModel();
    void generateVHDLTestbench();
    void runSimulation();
    void generateAnimation();
  void closeDiagram(int index, bool confirm = true);
    void closeDiagramTabs();
    void setCompilerPaths();
    void setCompilerOptions();
    void updateCursor();
    void resetCursor();
    void compilerPathUpdated(QString path); 
    void dumpModel(void); // for debug only
    void serverError(QString err);
    void currentDiagramChanged(int index); // Updates the diagram panel
    void showDiagramProperties(); // Shows the diagram panel (for the current diagram), with the focus on its name
    void showDiagramContextMenu(QPoint screenPos); // Right-click on the background of the current diagram

private:
    void createActions();
    void updateActions();
    void updateViewActions();
    void createMenus();
    void createToolbar();
    void createDockWindow(Model *model);
    bool loadFile(const QString &fname); // Returns false if the file could not be read (the user has been told)
    QStringList recentFiles() const; // Most recent first
    void setRecentFiles(const QStringList &files);
    void addRecentFile(const QString &fname);
    void updateRecentFilesMenu();
    // Undo/redo : a JSON snapshot of the model is recorded after each modification (see modelModified)
    void resetHistory(); // When a model is created or opened
    void recordSnapshot(); // Records the current state of the model, if it has changed
    void restoreSnapshot(const QString &snapshot);
    void updateUndoActions();
    QString findProgram(const QString &toolName) const; // Empty if not set or not found
    bool checkDotProgram(); // If dot cannot be found, proposes the built-in export instead and returns false
    void raiseDiagramPanel(); // Shows the diagram panel for the current diagram

    bool checkUnsavedChanges(); // Returns false if the current operation must be cancelled
    void beginUserOperation(); // To be called at the start of operations using the model (save, check, export, ...)
    QString getCurrentFileName();
    bool saveToFile(QString fname);
    QString generateRfsm(bool withTestbench);
    void openTextFile(QString fname);
    void openTextFiles(QString title, QStringList fname);
    void openImageFile(QString fname);
    void addDiagramTabs();
    void openResultFile(QString fname);
    void openResultFiles(QString title, QStringList fname);
    Diagram *currentDiagram();
    void checkCompilerVersion();
    
    std::unique_ptr<Model> model; // The model (ios + diagrams)
    ModelProperties *model_panel; // For editing model IOs
    QDockWidget* dock; // Holding the model_panel
    DiagramPanel *diagram_panel = nullptr; // For editing the properties of the current diagram
    QDockWidget* diagram_dock = nullptr; // Holding the diagram_panel (tabified with [dock])
    QTabWidget *diagrams; // The tabs holding the graphical representations of the model diagrams
    QFrame *toolbar;
    QButtonGroup *buttons;
    QStatusBar *statusBar;
    QList<TextViewer*> textViewers;
    QList<ImageViewer*> imageViewers;

    QAction *newModelAction;
    QAction *openFileAction;
    QAction *saveFileAction;
    QAction *saveFileAsAction;
    QAction *aboutAction;
    QAction *exitAction;
    QAction *checkDiagramAction;
    QAction *checkModelAction;
    QAction *checkModelWithStimuliAction;
    QAction *renderDotsAction;
    QAction *renderDotAction;
    QAction *generateRfsmModelAction;
    QAction *generateRfsmTestbenchAction;
    QAction *generateCTaskAction;
    QAction *generateSystemCModelAction;
    QAction *generateSystemCTestbenchAction;
    QAction *generateVHDLModelAction;
    QAction *generateVHDLTestbenchAction;
    QAction *runSimulationAction;
    QAction *generateAnimationAction;
    QAction *closeResultsAction;
    QAction *pathConfigAction;
    QAction *compilerOptionsAction;
    QActionGroup *modelActions;
    QAction* addDiagramAction;
    QAction* duplDiagramAction;
    QAction* exportDiagramAction;
    QAction* exportModelAction;
    QAction* dumpModelAction;
    QActionGroup *diagramActions;
    QAction* selectItemAction;
    QAction* addStateAction;
    QAction* addInitStateAction;
    QAction* addTransitionAction;
    QAction* addSelfTransitionAction;
    QAction* deleteItemAction;

    QMenu *fileMenu;
    QMenu *editMenu;
    QAction *undoAction;
    QAction *redoAction;
    QStringList history; // Snapshots of the model, oldest first
    int historyIndex = -1; // Index of the snapshot of the current state
    QString savedSnapshot; // Snapshot of the last saved (or opened) state
    bool snapshotPending = false;
    bool restoring = false;
    QMenu *recentFilesMenu = nullptr;
    QMenu *modelMenu;
    QMenu *compileMenu;
    QMenu *viewMenu;
    QMenu *configMenu;

    QToolBar *fileToolBar;
    QToolBar *modelToolBar;
    QToolBar *editToolBar;
    QToolBar *compileToolBar;

    QStringList compile(QString target, QString wDir, QString srcFile, QStringList args);
    QStringList getOutputFiles(QString target, QString wdir);
    void generate(QString target, bool withTestbench);
    QStringList runCompiler(QString target, bool withTestbench, bool *ok);
    QSet<QString> unsignedSignals() const;
    bool checkWithCompiler(bool withTestbench);
    QString detailedCompileError(const QStringList &args, const QString &wDir);
    void showCompileError(const QString &title, const QString &message, const QStringList &args, const QString &wDir);
    void customView(QString toolName, QStringList args, QString wDir, bool detach);
    void customView(QString toolName, QString fname, QString wDir);
    void exportDot();
    void exportRfsmModel();
    void exportRfsmTestbench();
    bool dotTransform(QFileInfo f, QString wDir);
    bool executeCmd(QString wDir, QString cmd, QStringList args, bool sync=true);
    bool isMainFile(QString fname);

    bool unsaved_changes;
    QString currentFileName;
    double currentScaleFactor;

    QCursor default_cursor;
    QMap<Globals::Mode,QCursor> cursors;
    void initCursors();

    static const QString title;

    void logMessage(QString msg);

public:
  void setUnsavedChanges(bool unsaved_changes = true);
};

