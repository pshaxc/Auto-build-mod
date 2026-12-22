#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/MusicDownloadManager.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

#include <string>
#include <vector>
#include <set>
#include <utility>
#include <cmath>
#include <fstream>
#include <random>
#include <algorithm>
#include <ctime>

using namespace geode::prelude;

struct BeatEvent {
    float timeSec;
    float localBpm;
    bool isDrop;
};

class SongBeatAnalyzer {
public:
    static std::vector<BeatEvent> analyzeLevelSong(LevelEditorLayer* editorLayer, float manualBpm, int maxBeats) {
        std::vector<BeatEvent> beats;
        if (!editorLayer || !editorLayer->m_levelSettings) return beats;

        std::string audioPath = "";
        auto settings = editorLayer->m_levelSettings;

        if (settings->m_level && settings->m_level->m_songID > 0) {
            auto mdm = MusicDownloadManager::sharedState();
            if (mdm) {
                std::string path = mdm->pathForSong(settings->m_level->m_songID);
                if (std::filesystem::exists(path)) {
                    audioPath = path;
                }
            }
        }

        if (audioPath.empty()) {
            std::string defaultTrack = settings->getAudioFileName();
            auto resolved = CCFileUtils::sharedFileUtils()->fullPathForFilename(defaultTrack.c_str(), false);
            if (!resolved.empty() && std::filesystem::exists(resolved)) {
                audioPath = resolved;
            }
        }

        if (manualBpm > 20.f) {
            float secPerBeat = 60.0f / manualBpm;
            for (int i = 0; i < maxBeats; i++) {
                beats.push_back({ i * secPerBeat, manualBpm, (i % 16 == 0) });
            }
            return beats;
        }

        std::vector<float> energyEnvelope;
        if (!audioPath.empty()) {
            std::ifstream file(audioPath, std::ios::binary);
            if (file.is_open()) {
                file.seekg(0, std::ios::end);
                size_t fileSize = file.tellg();
                file.seekg(0, std::ios::beg);

                size_t startOffset = std::min<size_t>(4096, fileSize);
                file.seekg(startOffset);

                size_t chunkSize = 2048;
                size_t maxChunks = std::min<size_t>(2400, (fileSize - startOffset) / chunkSize);
                std::vector<uint8_t> buffer(chunkSize);

                for (size_t c = 0; c < maxChunks; c++) {
                    file.read(reinterpret_cast<char*>(buffer.data()), chunkSize);
                    double variance = 0.0;
                    for (size_t j = 1; j < chunkSize; j++) {
                        int diff = std::abs(int(buffer[j]) - int(buffer[j - 1]));
                        variance += diff * diff;
                    }
                    energyEnvelope.push_back(static_cast<float>(std::sqrt(variance / chunkSize)));
                }
            }
        }

        float detectedBpm = 128.f;
        if (energyEnvelope.size() > 200) {
            float chunkDuration = 0.045f;
            int minLag = static_cast<int>((60.0f / 185.0f) / chunkDuration);
            int maxLag = static_cast<int>((60.0f / 85.0f) / chunkDuration);

            double bestScore = -1.0;
            int bestLag = static_cast<int>((60.0f / 128.0f) / chunkDuration);

            for (int lag = minLag; lag <= maxLag; lag++) {
                double corr = 0.0;
                for (size_t i = 0; i + lag < energyEnvelope.size(); i++) {
                    corr += energyEnvelope[i] * energyEnvelope[i + lag];
                }
                if (corr > bestScore) {
                    bestScore = corr;
                    bestLag = lag;
                }
            }
            detectedBpm = std::clamp(60.0f / (bestLag * chunkDuration), 85.f, 185.f);
        }

        float currentTime = 0.f;
        float currentBpm = detectedBpm;

        for (int i = 0; i < maxBeats; i++) {
            bool isDrop = false;
            if (!energyEnvelope.empty()) {
                size_t idx = std::min<size_t>(static_cast<size_t>(currentTime / 0.045f), energyEnvelope.size() - 1);
                float localEnergy = energyEnvelope[idx];

                if (i > 0 && i % 16 == 0 && idx > 32) {
                    float prevEnergy = energyEnvelope[idx - 32];
                    if (localEnergy > prevEnergy * 1.25f) {
                        isDrop = true;
                        currentBpm = std::min(190.f, detectedBpm * 1.15f);
                    } else if (localEnergy < prevEnergy * 0.75f) {
                        currentBpm = std::max(80.f, detectedBpm * 0.85f);
                    } else {
                        currentBpm = detectedBpm;
                    }
                }
            } else {
                isDrop = (i % 16 == 0);
            }

            beats.push_back({ currentTime, currentBpm, isDrop });
            currentTime += (60.0f / currentBpm);
        }

        return beats;
    }
};

class AutoModPopup : public geode::Popup {
protected:
    geode::TextInput* m_bpmInput = nullptr;
    geode::TextInput* m_beatsInput = nullptr;
    CCLabelBMFont* m_themeLabel = nullptr;
    int m_themeIndex = 0;

    const std::vector<std::string> m_themes = {
        "Theme: Cyber Neon",
        "Theme: Crimson Sunset",
        "Theme: Emerald Core"
    };

    bool init() override {
        if (!Popup::init(350.f, 260.f)) return false;

        this->setTitle("Auto Song Sync & Deco");
        auto winSize = m_mainLayer->getContentSize();

        m_bpmInput = geode::TextInput::create(135.f, "Auto / BPM", "bigFont.fnt");
        m_bpmInput->setString("Auto");
        m_bpmInput->setPosition({winSize.width / 2 - 75.f, winSize.height / 2 + 48.f});
        m_mainLayer->addChild(m_bpmInput);

        m_beatsInput = geode::TextInput::create(135.f, "Beats (e.g. 64)", "bigFont.fnt");
        m_beatsInput->setFilter("0123456789");
        m_beatsInput->setString("64");
        m_beatsInput->setPosition({winSize.width / 2 + 75.f, winSize.height / 2 + 48.f});
        m_mainLayer->addChild(m_beatsInput);

        m_themeLabel = CCLabelBMFont::create(m_themes[m_themeIndex].c_str(), "goldFont.fnt");
        m_themeLabel->setScale(0.65f);
        auto themeBtn = CCMenuItemSpriteExtra::create(
            m_themeLabel, this, menu_selector(AutoModPopup::onCycleTheme)
        );
        themeBtn->setPosition({winSize.width / 2, winSize.height / 2 + 5.f});

        auto layoutSpr = ButtonSprite::create("Generate Outline Layout", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        auto layoutBtn = CCMenuItemSpriteExtra::create(
            layoutSpr, this, menu_selector(AutoModPopup::onGenerateLayout)
        );
        layoutBtn->setPosition({winSize.width / 2, winSize.height / 2 - 40.f});

        auto decoSpr = ButtonSprite::create("Auto-Decorate Outlines", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoModPopup::onAutoDecorate)
        );
        decoBtn->setPosition({winSize.width / 2, winSize.height / 2 - 86.f});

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

    static float snapGrid(float val) {
        return std::round((val - 15.f) / 30.f) * 30.f + 15.f;
    }

    void onGenerateLayout(CCObject*) {
        auto editorLayer = LevelEditorLayer::get();
        auto editorUI = EditorUI::get();
        if (!editorLayer || !editorUI) return;

        float manualBpm = 0.f;
        std::string bpmStr = m_bpmInput->getString();
        if (bpmStr != "Auto" && bpmStr != "auto" && !bpmStr.empty()) {
            manualBpm = numFromString<float>(bpmStr).unwrapOr(0.f);
        }

        int totalBeats = numFromString<int>(m_beatsInput->getString()).unwrapOr(64);
        if (totalBeats <= 4) totalBeats = 64;

        auto beats = SongBeatAnalyzer::analyzeLevelSong(editorLayer, manualBpm, totalBeats);
        if (beats.empty()) return;

        std::mt19937 rng(static_cast<unsigned int>(std::time(nullptr)));
        std::uniform_int_distribution<int> patternDist(0, 4);

        std::string objString = "";
        std::set<std::pair<int, int>> placedBlocks;

        auto addOutlineBlock = [&](float x, float y) {
            float sx = snapGrid(x);
            float sy = snapGrid(y);
            int gx = static_cast<int>(sx);
            int gy = static_cast<int>(sy);
            if (placedBlocks.insert({gx, gy}).second) {
                objString += fmt::format("1,5,2,{},3,{};", sx, sy);
            }
        };

        auto addObj = [&](int id, float x, float y, float rot = 0.f) {
            objString += fmt::format("1,{},2,{},3,{},6,{};", id, x, y, rot);
        };

        auto buildPlatform = [&](float centerX, float topY, int widthBlocks) {
            for (int w = -widthBlocks / 2; w <= widthBlocks / 2; w++) {
                addOutlineBlock(centerX + (w * 30.f), topY);
                addOutlineBlock(centerX + (w * 30.f), topY - 30.f);
            }
        };

        float currentX = 315.f;
        float currentY = 105.f;
        float speedMult = 1.0f;
        int gamemode = 0;
        float lastBpm = beats[0].localBpm;

        for (size_t i = 0; i < beats.size(); i++) {
            const auto& beat = beats[i];

Use code with caution.
if (i > 0 && std::abs(beat.localBpm - lastBpm) > 8.f) {
if (beat.localBpm > lastBpm) {
addObj(202, currentX, currentY + 45.f);
speedMult = 1.243f;
} else {
addObj(201, currentX, currentY + 45.f);
speedMult = 1.0f;
}
lastBpm = beat.localBpm;
}
if (i > 0 && i % 16 == 0) {
gamemode = (gamemode + 1) % 3;
if (gamemode == 0) addObj(12, currentX, currentY + 45.f);
if (gamemode == 1) addObj(13, currentX, currentY + 60.f);
if (gamemode == 2) addObj(660, currentX, currentY + 60.f);
}
float dt = (i + 1 < beats.size()) ? (beats[i + 1].timeSec - beat.timeSec) : (60.0f / beat.localBpm);
float stepX = (311.58f * speedMult) * dt;
int choice = patternDist(rng);
if (gamemode == 0) {
if (choice == 0) {
buildPlatform(currentX, currentY, 4);
addObj(8, snapGrid(currentX), snapGrid(currentY) + 30.f);
} else if (choice == 1) {
currentY = std::min(255.f, currentY + 30.f);
buildPlatform(currentX, currentY, 3);
} else if (choice == 2) {
addObj(36, currentX, snapGrid(currentY) + 45.f);
} else if (choice == 3) {
buildPlatform(currentX, currentY, 3);
addObj(140, snapGrid(currentX), snapGrid(currentY) + 15.f);
currentY = std::min(285.f, currentY + 60.f);
} else {
currentY = std::max(75.f, currentY - 30.f);
buildPlatform(currentX, currentY, 3);
addObj(141, currentX + stepX * 0.5f, snapGrid(currentY) + 45.f);
}
}
else if (gamemode == 1) {
float corridorCenter = 165.f + std::sin(i * 0.6f) * 45.f;
buildPlatform(currentX, corridorCenter - 60.f, 4);
buildPlatform(currentX, corridorCenter + 90.f, 4);
if (i % 2 == 0) {
addObj(8, snapGrid(currentX), snapGrid(corridorCenter - 60.f) + 30.f);
} else {
addObj(8, snapGrid(currentX), snapGrid(corridorCenter + 60.f) - 30.f, 180.f);
}
currentY = corridorCenter - 60.f;
}
else {
float waveY = 165.f + ((i % 2 == 0) ? 45.f : -45.f);
buildPlatform(currentX, waveY - 60.f, 3);
buildPlatform(currentX, waveY + 90.f, 3);
if (beat.isDrop) {
addObj(10, currentX, waveY + 15.f);
}
currentY = waveY - 60.f;
}
currentX += stepX;
}
editorUI->pasteObjects(objString, false, false);
editorUI->updateButtons();
this->onClose(nullptr);
}
void onAutoDecorate(CCObject*) {
auto editorLayer = LevelEditorLayer::get();
auto editorUI = EditorUI::get();
if (!editorLayer || !editorUI || !editorLayer->m_objects) return;
std::set<std::pair<int, int>> blockGrid;
std::vector<GameObject*> blocks;
std::vector<GameObject*> spikes;
float maxX = 300.f;
for (auto obj : CCArrayExt<GameObject*>(editorLayer->m_objects)) {
if (!obj) continue;
float x = obj->getPositionX();
float y = obj->getPositionY();
if (x > maxX) maxX = x;
if (obj->m_objectID == 5 || obj->m_objectID == 1) {
int gx = static_cast(snapGrid(x));
int gy = static_cast(snapGrid(y));
blockGrid.insert({gx, gy});
blocks.push_back(obj);
} else if (obj->m_objectID == 8) {
spikes.push_back(obj);
}
}
int r1 = 0, g1 = 230, b1 = 255;
int r2 = 255, g2 = 20, b2 = 180;
int bgR = 10, bgG = 15, bgB = 45;
int grR = 5, grG = 10, grB = 30;
if (m_themeIndex == 1) {
r1 = 255; g1 = 110; b1 = 0;
r2 = 255; g2 = 20;  b2 = 70;
bgR = 45; bgG = 10; bgB = 20;
grR = 30; grG = 5;  grB = 12;
} else if (m_themeIndex == 2) {
r1 = 40;  g1 = 255; b1 = 130;
r2 = 0;   g2 = 180; b2 = 255;
bgR = 8;  bgG = 35; bgB = 25;
grR = 5;  grG = 22; grB = 15;
}
std::string decoString = "";
for (auto* blk : blocks) {
float x = snapGrid(blk->getPositionX());
float y = snapGrid(blk->getPositionY());
int gx = static_cast(x);
int gy = static_cast(y);
bool hasTop = blockGrid.count({gx, gy + 30}) > 0;
bool hasBottom = blockGrid.count({gx, gy - 30}) > 0;
bool hasLeft = blockGrid.count({gx - 30, gy}) > 0;
bool hasRight = blockGrid.count({gx + 30, gy}) > 0;
decoString += fmt::format("1,211,2,{},3,{},21,3,24,1;", x, y);
decoString += fmt::format("1,467,2,{},3,{},21,1,24,2,25,1;", x, y);
if (!hasTop) {
decoString += fmt::format("1,503,2,{},3,{},21,2,24,3;", x, y + 12.f);
decoString += fmt::format("1,1888,2,{},3,{},21,1,24,4;", x, y + 15.f);
}
if (!hasBottom) {
decoString += fmt::format("1,1888,2,{},3,{},6,180,21,2,24,4;", x, y - 15.f);
}
if (!hasLeft) {
decoString += fmt::format("1,503,2,{},3,{},6,-90,21,2,24,3;", x - 12.f, y);
}
if (!hasRight) {
decoString += fmt::format("1,503,2,{},3,{},6,90,21,2,24,3;", x + 12.f, y);
}
}
for (auto* spk : spikes) {
float x = spk->getPositionX();
float y = spk->getPositionY();
float rot = spk->getRotation();
decoString += fmt::format("1,218,2,{},3,{},6,{},21,2,24,3;", x, y, rot);
}
decoString += fmt::format("1,899,2,150,3,350,7,{},8,{},9,{},10,0.2,23,1000;", bgR, bgG, bgB);
decoString += fmt::format("1,899,2,150,3,380,7,{},8,{},9,{},10,0.2,23,1001;", grR, grG, grB);
decoString += fmt::format("1,899,2,150,3,410,7,18,8,18,9,26,10,0.2,23,3;");
float manualBpm = 0.f;
std::string bpmStr = m_bpmInput->getString();
if (bpmStr != "Auto" && bpmStr != "auto" && !bpmStr.empty()) {
manualBpm = numFromString(bpmStr).unwrapOr(0.f);
}
auto beats = SongBeatAnalyzer::analyzeLevelSong(editorLayer, manualBpm, 256);
float pulseX = 300.f;
for (size_t i = 0; i < beats.size() && pulseX <= maxX; i++) {
const auto& beat = beats[i];
float beatDur = 60.0f / beat.localBpm;
float stepX = 311.58f * beatDur;
if (i % 2 == 0) {
decoString += fmt::format(
"1,1006,2,{},3,350,7,{},8,{},9,{},45,0.02,46,{},47,{},51,1;",
pulseX, r1, g1, b1, beatDur * 0.15f, beatDur * 0.65f
);
} else {
decoString += fmt::format(
"1,1006,2,{},3,380,7,{},8,{},9,{},45,0.02,46,{},47,{},51,2;",
pulseX, r2, g2, b2, beatDur * 0.15f, beatDur * 0.65f
);
}
if (beat.isDrop) {
bool alt = ((i / 16) % 2 == 1);
int shiftBgR = alt ? std::min(255, r2 / 4) : bgR;
int shiftBgG = alt ? std::min(255, g2 / 4) : bgG;
int shiftBgB = alt ? std::min(255, b2 / 4) : bgB;
decoString += fmt::format(
"1,899,2,{},3,410,7,{},8,{},9,{},10,0.5,23,1000;",
pulseX, shiftBgR, shiftBgG, shiftBgB
);
decoString += fmt::format(
"1,1006,2,{},3,440,7,{},8,{},9,{},45,0.02,46,0.1,47,0.4,51,1000;",
pulseX, r1 / 2, g1 / 2, b1 / 2
);
}
pulseX += stepX;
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
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
};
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
