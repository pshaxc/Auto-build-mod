#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <string>
#include <cstdlib>

using namespace geode::prelude;

class AutoModPopup : public geode::Popup<> {
protected:
    geode::TextInput* m_bpmInput = nullptr;
    geode::TextInput* m_beatsInput = nullptr;

    bool setup() override {
        this->setTitle("BPM Layout Generator");
        auto winSize = m_mainLayer->getContentSize();

        // BPM Input Field
        m_bpmInput = geode::TextInput::create(120.f, "BPM (e.g. 128)", "bigFont.fnt");
        m_bpmInput->setFilter("0123456789.");
        m_bpmInput->setString("128");
        m_bpmInput->setPosition({winSize.width / 2 - 70.f, winSize.height / 2 + 25.f});
        m_mainLayer->addChild(m_bpmInput);

        // Total Beats Input Field
        m_beatsInput = geode::TextInput::create(120.f, "Beats (e.g. 32)", "bigFont.fnt");
        m_beatsInput->setFilter("0123456789");
        m_beatsInput->setString("32");
        m_beatsInput->setPosition({winSize.width / 2 + 70.f, winSize.height / 2 + 25.f});
        m_mainLayer->addChild(m_beatsInput);

        // Generate Layout Button
        auto layoutSpr = ButtonSprite::create("Generate Layout", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto layoutBtn = CCMenuItemSpriteExtra::create(
            layoutSpr, this, menu_selector(AutoModPopup::onGenerateLayout)
        );
        layoutBtn->setPosition({winSize.width / 2, winSize.height / 2 - 30.f});

        // Auto-Decorate Placeholder Button (We will build this next!)
        auto decoSpr = ButtonSprite::create("Auto-Decorate", "goldFont.fnt", "GJ_button_02.png", 0.75f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoModPopup::onAutoDecorate)
        );
        decoBtn->setPosition({winSize.width / 2, winSize.height / 2 - 75.f});

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->addChild(layoutBtn);
        menu->addChild(decoBtn);
        m_mainLayer->addChild(menu);

        return true;
    }

    void onGenerateLayout(CCObject*) {
        auto editorUI = EditorUI::get();
        if (!editorUI) return;

        // Read BPM and Beat count from the text boxes
        float bpm = numFromString<float>(m_bpmInput->getString()).unwrapOr(128.f);
        int totalBeats = numFromString<int>(m_beatsInput->getString()).unwrapOr(32);

        if (bpm <= 10.f) bpm = 128.f;
        if (totalBeats <= 0) totalBeats = 32;

        // 1x speed in Geometry Dash is ~311.58 units per second (1 block = 30 units)
        float secondsPerBeat = 60.0f / bpm;
        float unitsPerBeat = 311.58f * secondsPerBeat;

        std::string objString = "";
        float startX = 300.f; // Start 10 blocks in so player has time to react
        float currentY = 105.f; // Base height above the ground

        // Helper lambda to append an object to the GD object string
        auto addObj = [&](int id, float x, float y) {
            objString += fmt::format("1,{},2,{},3,{};", id, x, y);
        };

        for (int i = 0; i < totalBeats; i++) {
            float beatX = startX + (i * unitsPerBeat);
            int pattern = i % 4; // Rotate gameplay patterns every 4 beats

            if (pattern == 0) {
                // Beat 1: Standard platform block + spike jump on beat
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
                addObj(8, beatX, currentY + 30.f); // Object ID 8 = Spike
            } 
            else if (pattern == 1) {
                // Beat 2: Elevated landing platform synced to the beat
                currentY += 30.f;
                if (currentY > 255.f) currentY = 135.f; // Keep height in screen bounds
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
            } 
            else if (pattern == 2) {
                // Beat 3: Mid-air Yellow Jump Orb right on the beat
                addObj(36, beatX, currentY + 45.f); // Object ID 36 = Yellow Orb
            } 
            else {
                // Beat 4: Catch platform after the orb hit
                addObj(1, beatX - 30.f, currentY);
                addObj(1, beatX, currentY);
                addObj(1, beatX + 30.f, currentY);
            }
        }

        // Spawn all generated objects directly into the editor
        editorUI->pasteObjects(objString, false, false);
        editorUI->updateButtons();
        
        this->onClose(nullptr);
    }

    void onAutoDecorate(CCObject*) {
        FLAlertLayer::create("Coming Next", "Auto-Decorator module is ready to be added next!", "OK")->show();
    }

public:
    static AutoModPopup* create() {
        auto ret = new AutoModPopup();
        if (ret && ret->initAnchored(340.f, 230.f)) {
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
