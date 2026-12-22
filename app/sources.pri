# The sources of the application but its main(), also built by the tests.

# The version shown by the program: given by the one who builds (MACHINTRUC_VERSION in the environment, as the
# scripts of packaging/ do), else what git says of the sources. qmake reads it when it runs: run it again after a
# new commit or a new tag for the program to know it.
MACHINTRUC_VERSION = $$(MACHINTRUC_VERSION)
isEmpty(MACHINTRUC_VERSION) {
	MACHINTRUC_VERSION = $$system(git -C $$PWD describe --tags --always --dirty 2>/dev/null)
}
isEmpty(MACHINTRUC_VERSION): MACHINTRUC_VERSION = unknown
DEFINES += MACHINTRUC_VERSION=\\\"$$MACHINTRUC_VERSION\\\"

SOURCES += \
	$$PWD/DarkStyle.cpp \
	$$PWD/version.cpp \
	$$PWD/gui/appconfig.cpp \
	$$PWD/gui/shadercollection.cpp \
	$$PWD/gui/vumeter.cpp \
	$$PWD/gui/appdrag.cpp \
	$$PWD/gui/hintbar.cpp \
	$$PWD/gui/sidebutton.cpp \
	$$PWD/gui/monitorswitch.cpp \
	$$PWD/gui/scopes.cpp \
	$$PWD/gui/renderingdialog.cpp \
	$$PWD/gui/addtransitiondialog.cpp \
	$$PWD/gui/projectprofiledialog.cpp \
	$$PWD/gui/speedcurvedialog.cpp \
	$$PWD/gui/projectfile.cpp \
	$$PWD/gui/xmlizer.cpp \
	$$PWD/gui/clipboard.cpp \
	$$PWD/gui/topwindow.cpp \
	$$PWD/gui/projectclipspage.cpp \
	$$PWD/gui/fxpage.cpp \
	$$PWD/gui/fxsettingspage.cpp \
	$$PWD/gui/filtersdialog.cpp \
	$$PWD/gui/effectdemo.cpp \
	$$PWD/gui/presets.cpp \
	$$PWD/gui/graph.cpp \
	$$PWD/gui/grapheffectitem.cpp \
	$$PWD/gui/addclipsdialog.cpp \
	$$PWD/gui/filter/inputdouble.cpp \
	$$PWD/gui/filter/sliderdouble.cpp \
	$$PWD/gui/filter/sliderint.cpp \
	$$PWD/gui/filter/checkbox.cpp \
	$$PWD/gui/filter/colorchooser.cpp \
	$$PWD/gui/filter/filterwidget.cpp \
	$$PWD/gui/filter/colorwheel.cpp \
	$$PWD/gui/filter/textedit.cpp \
	$$PWD/gui/filter/shaderedit.cpp \
	$$PWD/gui/filter/statustext.cpp \
	$$PWD/gui/filter/combobox.cpp \
	$$PWD/gui/filter/filechoice.cpp \
	$$PWD/gui/filter/curveeditor.cpp \
	$$PWD/gui/filter/pickcolor.cpp \
	$$PWD/gui/filter/choice.cpp \
	$$PWD/gui/filter/linetext.cpp \
	$$PWD/gui/filter/analysisstatus.cpp \
	$$PWD/timeline/timeline.cpp \
	$$PWD/timeline/abstractviewitem.cpp \
	$$PWD/timeline/clipviewitem.cpp \
	$$PWD/timeline/transitionviewitem.cpp \
	$$PWD/timeline/clipeffectviewitem.cpp \
	$$PWD/timeline/cursorviewitem.cpp \
	$$PWD/timeline/trackviewitem.cpp \
	$$PWD/timeline/rulerviewitem.cpp \
	$$PWD/timeline/trackmargin.cpp \
	$$PWD/timeline/timelineoverview.cpp \
	$$PWD/timeline/selectwindowitem.cpp \
	$$PWD/animation/animeditor.cpp \
	$$PWD/animation/animscene.cpp \
	$$PWD/animation/animitem.cpp \
	$$PWD/animation/keyitem.cpp

HEADERS += \
	$$PWD/version.h \
	$$PWD/undo.h \
	$$PWD/DarkStyle.h \
	$$PWD/gui/appconfig.h \
	$$PWD/gui/shadercollection.h \
	$$PWD/gui/vumeter.h \
	$$PWD/gui/selectionbanner.h \
	$$PWD/gui/appdrag.h \
	$$PWD/gui/hintbar.h \
	$$PWD/gui/sidebutton.h \
	$$PWD/gui/monitorswitch.h \
	$$PWD/gui/scopes.h \
	$$PWD/gui/renderingdialog.h \
	$$PWD/gui/addtransitiondialog.h \
	$$PWD/gui/projectprofiledialog.h \
	$$PWD/gui/speedcurvedialog.h \
	$$PWD/gui/projectfile.h \
	$$PWD/gui/xmlizer.h \
	$$PWD/gui/clipboard.h \
	$$PWD/gui/topwindow.h \
	$$PWD/gui/projectclipspage.h \
	$$PWD/gui/fxgraphicsview.h \
	$$PWD/gui/fxpage.h \
	$$PWD/gui/fxsettingspage.h \
	$$PWD/gui/profiledialog.h \
	$$PWD/gui/filtersdialog.h \
	$$PWD/gui/sourcelistwidget.h \
	$$PWD/gui/effectlistview.h \
	$$PWD/gui/effectdemo.h \
	$$PWD/gui/presets.h \
	$$PWD/gui/graph.h \
	$$PWD/gui/grapheffectitem.h \
	$$PWD/gui/addclipsdialog.h \
	$$PWD/gui/filter/parameterwidget.h \
	$$PWD/gui/filter/inputdouble.h \
	$$PWD/gui/filter/sliderdouble.h \
	$$PWD/gui/filter/sliderint.h \
	$$PWD/gui/filter/checkbox.h \
	$$PWD/gui/filter/colorchooser.h \
	$$PWD/gui/filter/filterwidget.h \
	$$PWD/gui/filter/colorwheel.h \
	$$PWD/gui/filter/textedit.h \
	$$PWD/gui/filter/shaderedit.h \
	$$PWD/gui/filter/statustext.h \
	$$PWD/gui/filter/combobox.h \
	$$PWD/gui/filter/filechoice.h \
	$$PWD/gui/filter/curveeditor.h \
	$$PWD/gui/filter/pickcolor.h \
	$$PWD/gui/filter/choice.h \
	$$PWD/gui/filter/linetext.h \
	$$PWD/gui/filter/analysisstatus.h \
	$$PWD/timeline/timelinegraphicsview.h \
	$$PWD/timeline/timeline.h \
	$$PWD/timeline/typeitem.h \
	$$PWD/timeline/abstractviewitem.h \
	$$PWD/timeline/clipviewitem.h \
	$$PWD/timeline/transitionviewitem.h \
	$$PWD/timeline/clipeffectviewitem.h \
	$$PWD/timeline/cursorviewitem.h \
	$$PWD/timeline/trackviewitem.h \
	$$PWD/timeline/rulerviewitem.h \
	$$PWD/timeline/trackmargin.h \
	$$PWD/timeline/timelineoverview.h \
	$$PWD/selectionrect.h \
	$$PWD/gui/ask.h \
	$$PWD/gui/wheelguard.h \
	$$PWD/timeline/selectwindowitem.h \
	$$PWD/timeline/undoclipadd.h \
	$$PWD/timeline/undoclipmove.h \
	$$PWD/timeline/undoclipremove.h \
	$$PWD/timeline/undoclipresize.h \
	$$PWD/timeline/undoclipspeed.h \
	$$PWD/timeline/undoclipsplit.h \
	$$PWD/timeline/undoripple.h \
	$$PWD/timeline/undoroll.h \
	$$PWD/timeline/undoplayhead.h \
	$$PWD/timeline/undoeffectadd.h \
	$$PWD/timeline/undoeffectmove.h \
	$$PWD/timeline/undoeffectanim.h \
	$$PWD/timeline/undoeffectparam.h \
	$$PWD/timeline/undoeffectparams.h \
	$$PWD/timeline/undoeffectremove.h \
	$$PWD/timeline/undoeffectreorder.h \
	$$PWD/timeline/undoeffectbypass.h \
	$$PWD/timeline/undomute.h \
	$$PWD/timeline/muteicons.h \
	$$PWD/timeline/undoeffectresize.h \
	$$PWD/timeline/undotrackadd.h \
	$$PWD/timeline/undotransitionchanged.h \
	$$PWD/animation/animeditor.h \
	$$PWD/animation/animscene.h \
	$$PWD/animation/animitem.h \
	$$PWD/animation/keyitem.h

FORMS += \
	$$PWD/ui/mainwindow.ui \
	$$PWD/ui/projectprofile.ui \
	$$PWD/ui/projectclipspage.ui \
	$$PWD/ui/fxpage.ui \
	$$PWD/ui/fxsettingspage.ui \
	$$PWD/ui/profile.ui \
	$$PWD/ui/filters.ui \
	$$PWD/ui/animeditor.ui \
	$$PWD/ui/render.ui \
	$$PWD/ui/addclips.ui
