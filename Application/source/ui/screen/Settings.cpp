#include "Application.hpp"
#include <filesystem>
#include "nx/Backup.hpp"
#include "utils/Forwarder.hpp"
#include "utils/Lang.hpp"
#include "ui/screen/Settings.hpp"
#include "utils/Utils.hpp"

namespace Screen {
    Settings::Settings(Main::Application * a, ScreenCreate sc) : TabScreen(a, ScreenID::Settings) {
        this->createReason = sc;
    }

    void Settings::installForwarder() {
        this->prepareMessageBox();
        this->msgbox->addTopButton("common.buttonHint.ok"_lang, [this](){
            this->msgbox->close();
        });

        // Check if forwarder exists
        Utils::Forwarder::initVars();
        if (Utils::Forwarder::installed()) {
            Utils::Forwarder::uninstall();

        } else {
            // Show message if .nro isn't in right location
            if (!Utils::Forwarder::prepared()) {
                // Create text and add to overlay
                int bw, bh;
                this->msgbox->getBodySize(&bw, &bh);
                Aether::Element * body = new Aether::Element(0, 0, bw, bh);
                Aether::TextBlock * tb = new Aether::TextBlock(50, 40, "settings.other.replaceBox.error"_lang, 24, bw - 100);
                tb->setColour(this->app->theme()->text());
                body->addElement(tb);
                tb = new Aether::TextBlock(50, tb->y() + tb->h() + 20, "settings.other.replaceBox.errorMsg1"_lang + "\n/switch/NX-Activity-Log/NX-Activity-Log.nro\n\n" + "settings.other.replaceBox.errorMsg2"_lang + "\n" + "settings.other.replaceBox.errorMsg3"_lang, 20, body->w() - 100);
                tb->setColour(this->app->theme()->mutedText());
                body->addElement(tb);
                this->msgbox->setBodySize(bw, tb->y() + tb->h() + 40);
                this->msgbox->setBody(body);
                this->app->addOverlay(this->msgbox);
                return;
            }

            Utils::Forwarder::install();
        }

        // Create message box based on result
        if (Utils::Forwarder::installed()) {
            int bw, bh;
            this->msgbox->getBodySize(&bw, &bh);
            Aether::Element * body = new Aether::Element(0, 0, bw, bh);
            Aether::TextBlock * tb = new Aether::TextBlock(50, 40, "settings.other.replaceBox.success"_lang, 24, bw - 100);
            tb->setColour(this->app->theme()->text());
            body->addElement(tb);
            std::string str = std::string(Utils::Forwarder::atmosphere() ? "common.atmosphere"_lang + "  " : "") + std::string(Utils::Forwarder::reinx() ? "common.reinx"_lang + "  " : "") + std::string(Utils::Forwarder::sxos() ? "common.sxos"_lang : "");
            tb = new Aether::TextBlock(50, tb->y() + tb->h() + 20, "settings.other.replaceBox.successMsg1"_lang + "\n" + str + "\n\n" + "settings.other.replaceBox.successMsg2"_lang + "\n" + "settings.other.replaceBox.successMsg3"_lang, 20, bw - 100);
            tb->setColour(this->app->theme()->mutedText());
            body->addElement(tb);
            this->msgbox->setBodySize(bw, tb->y() + tb->h() + 40);
            this->msgbox->setBody(body);
            this->app->addOverlay(this->msgbox);
            this->optionPage->setValue("common.enabled"_lang);
        } else {
            this->optionPage->setValue("common.disabled"_lang);
        }
    }

    void Settings::prepareMessageBox() {
        delete this->msgbox;
        this->msgbox = new Aether::MessageBox();
        this->msgbox->setLineColour(this->app->theme()->mutedLine());
        this->msgbox->setRectangleColour(this->app->theme()->altBG());
        this->msgbox->setTextColour(this->app->theme()->accent());
    }

    void Settings::preparePopupList(std::string s) {
        // Remove previous overlay
        if (this->popuplist != nullptr) {
            delete this->popuplist;
        }

        this->popuplist = new Aether::PopupList(s);
        this->popuplist->setBackLabel("common.buttonHint.back"_lang);
        this->popuplist->setOKLabel("common.buttonHint.ok"_lang);
        this->popuplist->setBackgroundColour(this->app->theme()->altBG());
        this->popuplist->setHighlightColour(this->app->theme()->accent());
        this->popuplist->setLineColour(this->app->theme()->fg());
        this->popuplist->setListLineColour(this->app->theme()->mutedLine());
        this->popuplist->setTextColour(this->app->theme()->text());
    }

    void Settings::setupGenericMessageOverlay(const std::string & message) {
        this->prepareMessageBox();
        this->msgbox->addTopButton("common.buttonHint.ok"_lang, [this]() {
            this->msgbox->close();
        });

        int bw, bh;
        this->msgbox->getBodySize(&bw, &bh);
        Aether::Element * body = new Aether::Element(0, 0, bw, bh);
        Aether::TextBlock * tb = new Aether::TextBlock(50, 40, message, 24, bw - 100);
        tb->setColour(this->app->theme()->text());
        body->addElement(tb);
        this->msgbox->setBodySize(bw, tb->y() + tb->h() + 40);
        this->msgbox->setBody(body);
        this->app->addOverlay(this->msgbox);
    }

    void Settings::setupBackupOverlay() {
        const std::vector<std::string> names = NX::listBackups("");
        if (names.empty()) {
            this->setupGenericMessageOverlay("settings.backup.none"_lang);
            return;
        }
        this->preparePopupList("settings.backup.restore"_lang);
        for (const std::string & name : names) {
            this->popuplist->addEntry(name, [this, name]() {
                this->confirmRestore(name);
            }, false);
        }
        this->app->addOverlay(this->popuplist);
    }

    void Settings::confirmRestore(const std::string & name) {
        this->prepareMessageBox();
        this->msgbox->addLeftButton("common.buttonHint.cancel"_lang, [this]() {
            this->msgbox->close();
        });
        this->msgbox->addRightButton("settings.backup.confirm"_lang, [this, name]() {
            this->msgbox->close();
            // (left open, the app would write its old settings over the restored ones)
            if (this->app->restoreBackup(name)) {
                this->app->exit();
            } else {
                this->setupGenericMessageOverlay("settings.backup.failed"_lang);
            }
        });
        int bw, bh;
        this->msgbox->getBodySize(&bw, &bh);
        Aether::Element * body = new Aether::Element(0, 0, bw, bh);
        Aether::TextBlock * tb = new Aether::TextBlock(50, 40, name, 24, bw - 100);
        tb->setColour(this->app->theme()->text());
        body->addElement(tb);
        tb = new Aether::TextBlock(50, tb->y() + tb->h() + 20, "settings.backup.confirmBody"_lang, 20, bw - 100);
        tb->setColour(this->app->theme()->mutedText());
        body->addElement(tb);
        this->msgbox->setBodySize(bw, tb->y() + tb->h() + 40);
        this->msgbox->setBody(body);
        this->app->addOverlay(this->msgbox);
    }

    void Settings::setupLangOverlay() {
        this->preparePopupList("settings.appearance.language"_lang);

        // Add an entry for each language
        Language lang = this->app->config()->gLang();
        for (int i = 0; i < Language::TotalLanguages; i++) {
            Language l = (Language)i;
            this->popuplist->addEntry(toString(l), [this, lang, l](){
                if (lang != l) {
                    this->app->config()->setGLang(l);
                    Utils::Lang::setLanguage(l);
                    this->app->reinitScreens(ScreenCreate::Language);
                }
            }, lang == l);
        }

        this->app->addOverlay(this->popuplist);
    }

    void Settings::setupScreenOverlay() {
        this->preparePopupList("settings.launch.screen"_lang);

        // Add an entry for each sort method
        ScreenID s = this->app->config()->lScreen();
        this->popuplist->addEntry("common.screen.summary"_lang, [this](){
            this->app->config()->setLScreen(ScreenID::Summary);
            this->optionScreen->setValue("common.screen.summary"_lang);
        }, s == ScreenID::Summary);
        this->popuplist->addEntry("common.screen.activity"_lang, [this](){
            this->app->config()->setLScreen(ScreenID::RecentActivity);
            this->optionScreen->setValue("common.screen.activity"_lang);
        }, s == ScreenID::RecentActivity);
        this->popuplist->addEntry("common.screen.games"_lang, [this](){
            this->app->config()->setLScreen(ScreenID::AllActivity);
            this->optionScreen->setValue("common.screen.games"_lang);
        }, s == ScreenID::AllActivity);

        this->app->addOverlay(this->popuplist);
    }

    void Settings::setupSortOverlay() {
        this->preparePopupList("settings.launch.sort"_lang);

        // Add an entry for each sort method
        SortType sort = this->app->config()->lSort();
        for (int i = 0; i < SortType::TotalSorts; i++) {
            SortType s = (SortType)i;
            std::string str = toString(s);
            this->popuplist->addEntry(str, [this, str, s](){
                this->app->config()->setLSort(s);
                this->optionSort->setValue(str);
            }, sort == s);
        }

        this->app->addOverlay(this->popuplist);
    }

    void Settings::setupThemeOverlay() {
        this->preparePopupList("settings.appearance.theme.heading"_lang);

        // Add an entry for each theme type
        ThemeType theme = this->app->config()->gTheme();
        for (int i = 0; i < ThemeType::TotalThemes; i++) {
            ThemeType t = (ThemeType)i;
            this->popuplist->addEntry(toString(t), [this, theme, t](){
                if (theme != t) {
                    this->app->config()->setGTheme(t);
                    this->app->theme()->setTheme(t);
                    this->app->reinitScreens(ScreenCreate::Theme);
                }
            }, theme == t);
        }

        this->app->addOverlay(this->popuplist);
    }

    void Settings::setupViewOverlay() {
        this->preparePopupList("settings.launch.view"_lang);

        // Add an entry for each sort method
        ViewPeriod view = this->app->config()->lView();
        for (int i = 0; i < ViewPeriod::TotalViews; i++) {
            ViewPeriod v = (ViewPeriod)i;
            std::string str = toString(v);
            this->popuplist->addEntry(str, [this, str, v](){
                this->app->config()->setLView(v);
                this->optionView->setValue(str);
            }, view == v);
        }

        this->app->addOverlay(this->popuplist);
    }

    void Settings::showExportOverlay() {
        this->progressbox->setHeading("settings.importExport.exporting"_lang);
        this->progressbox->setValue(0);
        this->progressbox->reuse();
        this->app->addOverlay(this->progressbox);
    }

    void Settings::showImportOverlay() {
        this->progressbox->setHeading("settings.importExport.importing"_lang);
        this->progressbox->setValue(0);
        this->progressbox->reuse();
        this->app->addOverlay(this->progressbox);
    }

    void Settings::showDeleteImportedOverlay() {
        // Create msgbox
        this->prepareMessageBox();
        this->msgbox->addLeftButton("common.buttonHint.cancel"_lang, [this]() {
            this->msgbox->close();
        });
        this->msgbox->addRightButton("common.delete"_lang, [this](){
            // Delete file
            std::filesystem::remove("/switch/NX-Activity-Log/importedData.json");

            // Disable button
            this->optionDeleteImport->setTextColour(this->app->theme()->mutedLine());
            this->optionDeleteImport->setSelectable(false);
            this->optionDeleteImport->setTouchable(false);
            this->list->setFocused(this->optionHide);

            this->msgbox->close();
            this->setupGenericMessageOverlay("settings.importExport.deleteSuccessful"_lang);
        });

        // Add message box body
        int bw, bh;
        this->msgbox->getBodySize(&bw, &bh);
        Aether::Element * body = new Aether::Element(0, 0, bw, bh);
        Aether::TextBlock * tb = new Aether::TextBlock(50, 40, "settings.importExport.confirmDelete"_lang, 24, bw - 100);
        tb->setColour(this->app->theme()->text());
        body->addElement(tb);
        tb = new Aether::TextBlock(50, tb->y() + tb->h() + 20, "settings.importExport.confirmDeleteBody"_lang, 20, bw - 100);
        tb->setColour(this->app->theme()->mutedText());
        body->addElement(tb);
        this->msgbox->setBodySize(bw, tb->y() + tb->h() + 40);
        this->msgbox->setBody(body);
        this->app->addOverlay(this->msgbox);
    }

    void Settings::update(uint32_t dt) {
        Screen::update(dt);

        // Update the progressbox's value, closing the overlay once done
        this->progressbox->setValue(this->progressValue);
        if (this->progressValue >= 100) {
            this->progressbox->close();

            if (this->job == Job::Export) {
                this->setupGenericMessageOverlay("settings.importExport.exportSuccessful"_lang);

            } else if (this->job == Job::Import) {
                // Update delete button status
                bool hasData = std::filesystem::exists("/switch/NX-Activity-Log/importedData.json");
                this->optionDeleteImport->setTextColour(hasData ? this->app->theme()->text() : this->app->theme()->mutedLine());
                this->optionDeleteImport->setSelectable(hasData);
                this->optionDeleteImport->setTouchable(hasData);

                this->setupGenericMessageOverlay(this->progressValue > 100 ? "settings.importExport.importFailed"_lang : "settings.importExport.importSuccessful"_lang);
            }

            this->job = Job::None;
        }
    }

    void Settings::onLoad() {
        this->addHeader();

        // Create list
        this->list = new Aether::List(10, 88, 1260, 559);
        this->list->setCatchup(11);
        this->list->setScrollBarColour(this->app->theme()->mutedLine());

        // ===== APPEARANCE =====
        Aether::ListHeading * lh = new Aether::ListHeading("settings.appearance.heading"_lang);
        lh->setRectColour(this->app->theme()->mutedLine());
        lh->setTextColour(this->app->theme()->text());
        this->list->addElement(lh);

        this->list->addElement(new Aether::ListSeparator(20));

        // LANGUAGE
        this->optionLang = new Aether::ListOption("settings.appearance.language"_lang, toString(this->app->config()->gLang()), [this](){
            this->setupLangOverlay();
        });
        this->optionLang->setHintColour(this->app->theme()->text());
        this->optionLang->setValueColour(this->app->theme()->accent());
        this->optionLang->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionLang);

        // THEME
        this->optionTheme = new Aether::ListOption("settings.appearance.theme.heading"_lang, toString(this->app->config()->gTheme()), [this](){
            this->setupThemeOverlay();
        });
        this->optionTheme->setHintColour(this->app->theme()->text());
        this->optionTheme->setValueColour(this->app->theme()->accent());
        this->optionTheme->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionTheme);
        Aether::ListComment * lc = new Aether::ListComment("settings.appearance.themeHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->optionThemeEdit = new Aether::ListButton("settings.appearance.themeEdit"_lang, [this]() {
            this->app->pushScreen();
            this->app->setScreen(ScreenID::CustomTheme);
        });
        this->optionThemeEdit->setLineColour(this->app->theme()->mutedLine());
        // Customize button only enabled if theme is set to custom
        if (this->app->config()->gTheme() == ThemeType::Custom) {
            this->optionThemeEdit->setTextColour(this->app->theme()->text());
        } else {
            this->optionThemeEdit->setTextColour(this->app->theme()->mutedText());
            this->optionThemeEdit->setSelectable(false);
            this->optionThemeEdit->setTouchable(false);
        }
        this->list->addElement(this->optionThemeEdit);

        this->list->addElement(new Aether::ListSeparator());

        // GRAPH VALUES
        this->optionGraph = new Aether::ListOption("settings.appearance.graph"_lang, (this->app->config()->gGraph() ? "common.yes"_lang : "common.no"_lang), [this](){
            this->app->config()->setGGraph(!this->app->config()->gGraph());
            this->optionGraph->setValue((this->app->config()->gGraph() ? "common.yes"_lang : "common.no"_lang));
            this->optionGraph->setValueColour((this->app->config()->gGraph() ? this->app->theme()->accent() : this->app->theme()->mutedText()));
        });
        this->optionGraph->setHintColour(this->app->theme()->text());
        this->optionGraph->setValueColour((this->app->config()->gGraph() ? this->app->theme()->accent() : this->app->theme()->mutedText()));
        this->optionGraph->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionGraph);

        // USE 24H
        this->option24H = new Aether::ListOption("settings.appearance.24H"_lang, (this->app->config()->gIs24H() ? "common.yes"_lang : "common.no"_lang), [this](){
            this->app->config()->setGIs24H(!this->app->config()->gIs24H());
            this->option24H->setValue((this->app->config()->gIs24H() ? "common.yes"_lang : "common.no"_lang));
            this->option24H->setValueColour((this->app->config()->gIs24H() ? this->app->theme()->accent() : this->app->theme()->mutedText()));
        });
        this->option24H->setHintColour(this->app->theme()->text());
        this->option24H->setValueColour((this->app->config()->gIs24H() ? this->app->theme()->accent() : this->app->theme()->mutedText()));
        this->option24H->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->option24H);

        this->list->addElement(new Aether::ListSeparator());

        // ===== LAUNCH OPTIONS =====
        lh = new Aether::ListHeading("settings.launch.heading"_lang);
        lh->setRectColour(this->app->theme()->mutedLine());
        lh->setTextColour(this->app->theme()->text());
        this->list->addElement(lh);

        this->list->addElement(new Aether::ListSeparator(20));

        // SCREEN
        std::string str = "";
        switch (this->app->config()->lScreen()) {
            case ScreenID::Summary:
                str = "common.screen.summary"_lang;
                break;

            case ScreenID::RecentActivity:
                str = "common.screen.activity"_lang;
                break;

            case ScreenID::AllActivity:
                str = "common.screen.games"_lang;
                break;

            default:
                // Never called but I don't like compiler warnings
                break;
        }
        this->optionScreen = new Aether::ListOption("settings.launch.screen"_lang, str, [this]() {
            this->setupScreenOverlay();
        });
        this->optionScreen->setHintColour(this->app->theme()->text());
        this->optionScreen->setValueColour(this->app->theme()->accent());
        this->optionScreen->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionScreen);
        lc = new Aether::ListComment("settings.launch.screenHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        // SORT METHOD
        this->optionSort = new Aether::ListOption("settings.launch.sort"_lang, toString(this->app->config()->lSort()), [this](){
            this->setupSortOverlay();
        });
        this->optionSort->setHintColour(this->app->theme()->text());
        this->optionSort->setValueColour(this->app->theme()->accent());
        this->optionSort->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionSort);
        lc = new Aether::ListComment("settings.launch.sortHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        // VIEW
        this->optionView = new Aether::ListOption("settings.launch.view"_lang, toString(this->app->config()->lView()), [this](){
            this->setupViewOverlay();
        });
        this->optionView->setHintColour(this->app->theme()->text());
        this->optionView->setValueColour(this->app->theme()->accent());
        this->optionView->setLineColour(this->app->theme()->mutedLine());
        this->list->addElement(this->optionView);
        lc = new Aether::ListComment("settings.launch.viewHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->list->addElement(new Aether::ListSeparator());

        // ===== BACKUP =====
        lh = new Aether::ListHeading("settings.backup.heading"_lang);
        lh->setRectColour(this->app->theme()->mutedLine());
        lh->setTextColour(this->app->theme()->text());
        this->list->addElement(lh);
        this->list->addElement(new Aether::ListSeparator(20));
        Aether::ListButton * lb = new Aether::ListButton("settings.backup.save"_lang, [this]() {
            this->setupGenericMessageOverlay(this->app->saveBackup() ? "settings.backup.saved"_lang : "settings.backup.saveFailed"_lang);
        });
        lb->setLineColour(this->app->theme()->mutedLine());
        lb->setTextColour(this->app->theme()->text());
        this->list->addElement(lb);
        lc = new Aether::ListComment("settings.backup.saveHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);
        lb = new Aether::ListButton("settings.backup.restore"_lang, [this]() {
            this->setupBackupOverlay();
        });
        lb->setLineColour(this->app->theme()->mutedLine());
        lb->setTextColour(this->app->theme()->text());
        this->list->addElement(lb);
        lc = new Aether::ListComment("settings.backup.restoreHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);
        this->list->addElement(new Aether::ListSeparator());

        // ===== IMPORT/EXPORT =====
        lh = new Aether::ListHeading("settings.importExport.heading"_lang);
        lh->setRectColour(this->app->theme()->mutedLine());
        lh->setTextColour(this->app->theme()->text());
        this->list->addElement(lh);

        this->list->addElement(new Aether::ListSeparator(20));

        // EXPORT
        lb = new Aether::ListButton("settings.importExport.export"_lang, [this]() {
            this->showExportOverlay();
            this->app->exportToJSON(this->progressValue);
            this->job = Job::Export;
        });
        lb->setLineColour(this->app->theme()->mutedLine());
        lb->setTextColour(this->app->theme()->text());
        this->list->addElement(lb);
        lc = new Aether::ListComment("settings.importExport.exportHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->list->addElement(new Aether::ListSeparator(20));

        // IMPORT
        lb = new Aether::ListButton("settings.importExport.import"_lang, [this]() {
            if (!std::filesystem::exists("/switch/NX-Activity-Log/import.json")) {
                this->setupGenericMessageOverlay("settings.importExport.noImportFile"_lang);
                return;
            }

            this->showImportOverlay();
            this->app->importFromJSON(this->progressValue);
            this->job = Job::Import;
        });
        lb->setLineColour(this->app->theme()->mutedLine());
        lb->setTextColour(this->app->theme()->text());
        this->list->addElement(lb);
        lc = new Aether::ListComment("settings.importExport.importHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        // DELETE IMPORTED DATA
        bool hasData = std::filesystem::exists("/switch/NX-Activity-Log/importedData.json");
        this->optionDeleteImport = new Aether::ListButton("settings.importExport.deleteImport"_lang, [this]() {
            this->showDeleteImportedOverlay();
        });
        this->optionDeleteImport->setLineColour(this->app->theme()->mutedLine());
        this->optionDeleteImport->setTextColour(hasData ? this->app->theme()->text() : this->app->theme()->mutedText());
        if (!hasData) {
            // Disable if no imported data
            this->optionDeleteImport->setSelectable(false);
            this->optionDeleteImport->setTouchable(false);
        }
        this->list->addElement(this->optionDeleteImport);
        lc = new Aether::ListComment("settings.importExport.deleteImportHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->list->addElement(new Aether::ListSeparator(20));

        // ===== OTHERS =====
        lh = new Aether::ListHeading("settings.other.heading"_lang);
        lh->setRectColour(this->app->theme()->mutedLine());
        lh->setTextColour(this->app->theme()->text());
        this->list->addElement(lh);

        this->list->addElement(new Aether::ListSeparator(20));

        // ADJUST PLAYTIME
        this->optionAdjust = new Aether::ListButton("settings.other.adjust"_lang, [this]() {
            this->app->pushScreen();
            this->app->setScreen(ScreenID::AdjustPlaytime);
        });
        this->optionAdjust->setLineColour(this->app->theme()->mutedLine());
        this->optionAdjust->setTextColour(this->app->theme()->text());
        this->list->addElement(this->optionAdjust);
        lc = new Aether::ListComment("settings.other.adjustHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        // HIDE TITLES
        this->optionHide = new Aether::ListButton("settings.other.hide"_lang, [this](){
            this->app->pushScreen();
            this->app->setScreen(ScreenID::HideTitles);
        });
        this->optionHide->setLineColour(this->app->theme()->mutedLine());
        this->optionHide->setTextColour(this->app->theme()->text());
        this->list->addElement(this->optionHide);
        lc = new Aether::ListComment("settings.other.hideHint"_lang);
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->list->addElement(new Aether::ListSeparator());

        // INFORMATION
        lc = new Aether::ListComment("settings.translations"_lang + "\nChinese: tiansongyu\nFrench: xRock\nGerman: Ayk\nItalian: reinzanini\nKorean: jhs516\nPortugese: evertonstz\nRussian: Sookie69\nSpanish: ivanmarban\nTurkish: fpscan");
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);
        lc = new Aether::ListComment("PlayTrace v" + std::string(VER_STRING) + "\nBased on NX Activity Log, (c) 2020 tallbl0nde (MIT)\nhttps://github.com/tallbl0nde/NX-Activity-Log\nhttps://ko-fi.com/tallbl0nde"
            "\n\nnx2-flow: Olmectron\nNUPlay: amariscalc, Riky_Xerez\n\n/switch/NX-Activity-Log/licenses.txt");
        lc->setTextColour(this->app->theme()->mutedText());
        this->list->addElement(lc);

        this->addElement(this->list);

        this->msgbox = nullptr;

        // Create base progress box
        this->progressValue = 0;
        this->progressbox = new CustomOvl::ProgressBox();
        this->progressbox->setBackgroundColour(this->app->theme()->altBG());
        this->progressbox->setBarBackgroundColour(this->app->theme()->mutedLine());
        this->progressbox->setBarForegroundColour(this->app->theme()->accent());
        this->progressbox->setTextColour(this->app->theme()->text());

        this->popuplist = nullptr;

        // Activate appropriate item if necessary
        this->setFocussed(this->list);
        if (this->createReason == ScreenCreate::Language) {
            this->list->setFocussed(this->optionLang);
        } else if (this->createReason == ScreenCreate::Theme) {
            this->list->setFocussed(this->optionTheme);
        } else if (this->createReason == ScreenCreate::ThemeEdit) {
            this->list->setFocussed(this->optionThemeEdit);
        }

        this->createReason = ScreenCreate::Normal;
        this->job = Job::None;
    }

    void Settings::onUnload() {
        this->removeHeader();
        this->removeElement(this->list);
        delete this->msgbox;
        delete this->popuplist;
        delete this->progressbox;
    }
};
