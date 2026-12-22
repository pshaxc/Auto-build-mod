#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <string>
#include <vector>

using namespace geode::prelude;

class AutoModPopup : public geode::Popup<> {
protected:
    geode::TextInput* m_bpmInput = nullptr;
    geode::TextInput* m_beatsInput = nullptr;
    CCLabelBMFont* m_themeLabel = nullptr;
    int m_themeIndex = 0;

    const std::vector<std::string> m_themes = {
        "Theme: Neon",
        "Theme: Sunset",
        "Theme: Cyber"
    };

    bool setup() override {
        this->setTitle("Auto Layout & Deco");
        auto winSize = m_mainLayer->getContentSize();

        // BPM Input Field
        m_bpmInput = geode::TextInput::create(125.f, "BPM (e.g. 128)", "bigFont.fnt");
        m_bpmInput->setFilter("0123456789.");
        m_bpmInput->setString("128");
        m_bpmInput->setPosition({winSize.width / 2 - 70.f, winSize.height / 2 + 45.f});
        m_mainLayer->addChild(m_bpmInput);

        // Total Beats Input Field
        m_beatsInput = geode::TextInput::create(125.f, "Beats (e.g. 32)", "bigFont.fnt");
        m_beatsInput->setFilter("0123456789");
        m_beatsInput->setString("32");
        m_beatsInput->setPosition({winSize.width / 2 + 70.f, winSize.height / 2 + 45.f});
        m_mainLayer->addChild(m_beatsInput);

        // Theme Selector Button
        m_themeLabel = CCLabelBMFont::create(m_themes[m_themeIndex].c_str(), "goldFont.fnt");
        m_themeLabel->setScale(0.65f);
        auto themeBtn = CCMenuItemSpriteExtra::create(
            m_themeLabel, this, menu_selector(AutoModPopup::onCycleTheme)
        );
        themeBtn->setPosition({winSize.width / 2, winSize.height / 2 + 5.f});

        // Generate Layout Button
        auto layoutSpr = ButtonSprite::create("Generate Layout", "goldFont.fnt", "GJ_button_01.png", 0.75f);
        auto layoutBtn = CCMenuItemSpriteExtra::create(
            layoutSpr, this, menu_selector(AutoModPopup::onGenerateLayout)
        );
        layoutBtn->setPosition({winSize.width / 2, winSize.height / 2 - 38.f});

        // Auto-Decorate Button
        auto decoSpr = ButtonSprite::create("Auto-Decorate", "goldFont.fnt", "GJ_button_02.png", 0.75f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoModPopup::onAutoDecorate)
        );
        decoBtn->setPosition({winSize.width / 2, winSize.height / 2 - 82.f});

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->addChild(themeBtn);
        menu->addChild(layoutBtn);
        menu->addChild(decoBtn);
        m_mainLayer->addChild(menu);

        return true;
    }

    void onCycleTheme(CCObject*) {
        m_themeIndex = (m_themeIndex + 1) % m_themes.size();
        m_themeLabel->setString(m_themes[m_themeIndex].c_str());
    }

    void onGenerateLayout(CCObject*) {
        auto editorUI = EditorUI::get();
        if (!editorUI) return;

        float bpm = numFromString<float>(m_bpmInput->getString()).unwrapOr(128.f);
        int totalBeats = numFromString<int>(m_beatsInput->getString()).unwrapOr(32);

        if (bpm <= 10.f) bpm = 128.f;
        if (totalBeats <= 0) totalBeats = 32;

        float secondsPerBeat = 60.0f / bpm;
        float unitsPerBeat = 311.58f * secondsPerBeat;

        std::string objString = "";
        float startX = 300.f;
        float currentY = 105.f;

        auto addObj = [&](int id, float x, float y) {
            objString += fmt::format("1,{},2,{},3,{};", id, x, y);
        };

        for (int i = 0; i < totalBeats; i++) {
            float beatX = startX + (i * unitsPerBeat);
            int pattern = i % 4;

            if (pattern == 0) {
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
                addObj(8, beatX, currentY + 30.f);
            } 
            else if (pattern == 1) {
                currentY += 30.f;
                if (currentY > 255.f) currentY = 135.f;
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
            } 
            else if (pattern == 2) {
                addObj(36, beatX, currentY + 45.f);
            } 
            else {
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
            }
        }

        editorUI->pasteObjects(objString, false, false);
        editorUI->updateButtons();
        this->onClose(nullptr);
    }

    void onAutoDecorate(CCObject*) {
        auto editorLayer = LevelEditorLayer::get();
        auto editorUI = EditorUI::get();
        if (!editorLayer || !editorUI || !editorLayer->m_objects) return;

        float bpm = numFromString<float>(m_bpmInput->getString()).unwrapOr(128.f);
        if (bpm <= 10.f) bpm = 128.f;

        // Define RGB colors based on selected theme
        int r1 = 0, g1 = 255, b1 = 255; // Primary pulse color (Neon Cyan)
        int r2 = 255, g2 = 0, b2 = 200; // Secondary accent color (Neon Magenta)

        if (m_themeIndex == 1) { // Sunset
            r1 = 255; g1 = 120; b1 = 0;
            r2 = 255; g2 = 30;  b2 = 80;
        } else if (m_themeIndex == 2) { // Cyber
            r1 = 50;  g1 = 255; b1 = 100;
            r2 = 0;   g2 = 150; b2 = 255;
        }

        std::string decoString = "";
        float maxX = 300.f;

        // Scan every existing object in the editor
        for (auto obj : CCArrayExt<GameObject*>(editorLayer->m_objects)) {
            if (!obj) continue;

            float x = obj->getPositionX();
            float y = obj->getPositionY();
            if (x > maxX) maxX = x;

            if (obj->m_objectID == 1) {
                // Layer 1: Inner block core detail on Z-Layer 1, Color Channel 1
                decoString += fmt::format("1,211,2,{},3,{},21,1,24,1;", x, y);
                // Layer 2: Top glow highlight on Z-Layer 3, Color Channel 2
                decoString += fmt::format("1,503,2,{},3,{},21,2,24,3;", x, y + 12.f);
            } 
            else if (obj->m_objectID == 8) {
                // Add glowing outline spike overlay on Color Channel 2
                decoString += fmt::format("1,218,2,{},3,{},21,2,24,3;", x, y);
            }
        }

        // Place beat-synced Pulse Triggers (ID 1006) along the top of the level
        float unitsPerBeat = 311.58f * (60.0f / bpm);
        float holdTime = (60.0f / bpm) * 0.15f;
        float fadeOutTime = (60.0f / bpm) * 0.65f;

        int beatIndex = 0;
        for (float pulseX = 300.f; pulseX <= maxX; pulseX += unitsPerBeat) {
            // Alternate pulsing Color Channel 1 and Color Channel 2 every beat
            if (beatIndex % 2 == 0) {
                decoString += fmt::format(
                    "1,1006,2,{},3,380,7,{},8,{},9,{},45,0.02,46,{},47,{},51,1;",
                    pulseX, r1, g1, b1, holdTime, fadeOutTime
                );
            } else {
                decoString += fmt::format(
                    "1,1006,2,{},3,410,7,{},8,{},9,{},45,0.02,46,{},47,{},51,2;",
                    pulseX, r2, g2, b2, holdTime, fadeOutTime
                );
            }
            beatIndex++;
        }

        if (!decoString.empty()) {
            editorUI->pasteObjects(decoString, false, false);
            editorUI->updateButtons();
        }

        this->onClose(nullptr);
    }

public:
    static AutoModPopup* create() {
        auto ret = new AutoModPopup();
        if (ret && ret->initAnchored(340.f, 250.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Hook EditorUI to add our menu button to the top-right bar
class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto btnSpr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        btnSpr->setScale(0.75f);

        auto myBtn = CCMenuItemSpriteExtra::create(
            btnSpr, this, menu_selector(MyEditorUI::onOpenModMenu)
        );

        if (auto menu = this->getChildByID("undo-menu")) {
            menu->addChild(myBtn);
            menu->updateLayout();
        }

        return true;
    }

    void onOpenModMenu(CCObject*) {
        AutoModPopup::create()->show();
    }
};
