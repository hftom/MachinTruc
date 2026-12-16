TEMPLATE = subdirs
CONFIG += ordered

SUBDIRS += \
	core \
	app

app.depends = core

TRANSLATIONS = \
	machintruc_fr.ts \
	machintruc_es.ts \
	machintruc_de.ts \
	machintruc_pt.ts \
	machintruc_it.ts
