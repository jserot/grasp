#!include(../config) { error("Cannot open config file. Run configure script in top directory") }

#CONFIG   += debug
QT       += widgets network

QMAKE_CXXFLAGS += -Wno-return-type

# Application version, read from the top-level VERSION file (containing "VERSION=x.y.z")
GRASP_VERSION = $$section($$list($$cat(../VERSION, lines)), =, 1, 1)
DEFINES += GRASP_VERSION=\\\"$$GRASP_VERSION\\\"

HEADERS += include/nlohmann_json.h \
           globals.h \
           transition.h  \
           state.h  \
           iov.h  \
           diagram.h  \
           diagramPanel.h  \
           model.h  \
           commandExec.h \
           fragment.h \
           request.h \
           response.h \
           compiler.h \
           dynamicPanel.h \
           stateValuations.h \
           stateProperties.h \
           transitionGuards.h \
           transitionActions.h \
           transitionProperties.h \
           iovPanel.h \
           ChronogramEditorWidget.h \
           MultiTrackChronogramView.h \
           TrackStimulus.h \
           StimulusEditorDialog.h \
           StimulusScenario.h \
           StimulusTrack.h \
           modelProperties.h \
           stimulus.h \
           command.h \
           imageViewer.h \
           vcdViewer.h \
           animation.h \
           textViewer.h \
           textsViewer.h \
           textProperties.h \
           viewerSize.h \
           fieldValidation.h \
           syntaxHighlighters.h \
           compilerPaths.h \
           compilerOption.h \
           compilerOptions.h \
           debug.h \
           mainwindow.h
SOURCES += transition.cpp \
           globals.cpp \
           state.cpp \
           iov.cpp  \
           diagram.cpp \
           diagramPanel.cpp  \
           model.cpp \
           commandExec.cpp \
           fragment.cpp \
           request.cpp \
           response.cpp \
           compiler.cpp \
           dynamicPanel.cpp \
           stateValuations.cpp \
           stateProperties.cpp \
           transitionGuards.cpp \
           transitionActions.cpp \
           transitionProperties.cpp \
           iovPanel.cpp \
           ChronogramEditorWidget.cpp \
           MultiTrackChronogramView.cpp \
           StimulusEditorDialog.cpp \
           StimulusScenario.cpp \
           StimulusTrack.cpp \
           modelProperties.cpp \
           stimulus.cpp \
           command.cpp \
           syntaxHighlighters.cpp \
           compilerPaths.cpp \
           compilerOption.cpp \
           compilerOptions.cpp \
           textViewer.cpp \
           textsViewer.cpp \
           textProperties.cpp \
           imageViewer.cpp \
           vcdViewer.cpp \
           animation.cpp \
           debug.cpp \
           main.cpp \
           mainwindow.cpp

RESOURCES = resources.qrc

# The options spec file is looked for next to the executable (see AppFiles::optionsSpecFile)
macx {
  options_spec.files = options_spec.txt
  options_spec.path = Contents/MacOS
  QMAKE_BUNDLE_DATA += options_spec
}

# install
target.path = .
INSTALLS += target
