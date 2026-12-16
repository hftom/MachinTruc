#include "AutoTest.h"



class TestPresets : public QObject
{
	Q_OBJECT
private slots:
	void initTestCase();
	// the files of the application are made here when PRESETS_DIR says where, and the thumbnails are written where PRESETS_IMAGES says
	void writeShippedPresets();
	void everyShippedPresetIsRead();
	void shippedCreditsAreTranslated();
	void shippedNamesAreTranslated();
	void presetsKeepTheirEffects();
	void thumbnailsShowTheEffects();
	void userPresetsAreSavedReplacedAndDeleted();
	void unreadableFilesAreIgnored();
};

DECLARE_TEST(TestPresets)
