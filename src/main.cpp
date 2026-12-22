#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <cmath>
#include <set>

using namespace geode::prelude;

static std::set<int> usedGroups(LevelEditorLayer* editor) {
    std::set<int> used;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_groups) {
            for (int i = 0; i < obj->m_groupCount; i++) used.insert(obj->m_groups->at(i));
        }
        // groups that a trigger points at count as used too
        if (auto trigger = typeinfo_cast<EffectGameObject*>(obj)) {
            used.insert(trigger->m_targetGroupID);
            used.insert(trigger->m_centerGroupID);
        }
    }
    return used;
}

static int takeGroup(std::set<int>& used) {
    for (int i = 1; i <= 9999; i++) {
        if (used.insert(i).second) return i;
    }
    return 0;
}

static std::string obj(int id, float x, float y, std::string const& extra = "") {
    return fmt::format("1,{},2,{},3,{}{};", id, x, y, extra);
}
// a trigger that runs when the player passes it
static std::string trigger(int id, float x, float y, std::string const& extra) {
    return obj(id, x, y, ",36,1" + extra);
}
// a ring made from small blocks without hitboxes, in player colors
static std::string ring(float x, float y) {
    std::string out;
    for (int i = 0; i < 20; i++) {
        float a = i * 6.2831853f / 20;
        out += obj(211, x + std::cos(a) * 30, y + std::sin(a) * 60,
            fmt::format(",121,1,32,0.25,21,{}", i % 2 ? 1005 : 1006));
    }
    return out;
}

// "Void Knight": x, y, width, height (1 = one block), rotation, color, layer
struct Part { float x, y, w, h, r; int color, z; };
static const Part MODEL[] = {
    { 0, 0, 1.05f, 1.05f, 0, 1010, 1 },     // black outline
    { 0, 0, .90f, .90f, 0, 1005, 2 },       // armor
    { 0, -9, .90f, .28f, 0, 1006, 3 },      // chin guard
    { 0, 3, .74f, .36f, 0, 1010, 4 },       // visor
    { -5, 3, .22f, .10f, 20, 1011, 5 },     // left eye
    { 5, 3, .22f, .10f, -20, 1011, 5 },     // right eye
    { -12, 17, .22f, .55f, -35, 1006, 0 },  // left horn
    { 12, 17, .22f, .55f, 35, 1006, 0 },    // right horn
    { -18, -3, .34f, .34f, 45, 1006, 0 },   // left shoulder
    { 18, -3, .34f, .34f, 45, 1006, 0 },    // right shoulder
    { 0, -10, .18f, .18f, 45, 1011, 5 },    // core gem
};

class $modify(SlamEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto win = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Slam"), this, menu_selector(SlamEditorUI::onSlam));
        button->setScale(.6f);
        button->m_baseScale = .6f;
        button->setPosition({ 90.f, win.height - 65.f });
        menu->addChild(button);
        this->addChild(menu, 10);
        return true;
    }

    void onSlam(CCObject*) {
        auto used = usedGroups(m_editorLayer);
        int orb = takeGroup(used), follow = takeGroup(used);
        int events = takeGroup(used), enable = takeGroup(used);
        int disable = takeGroup(used);
        int model = takeGroup(used), anchor = takeGroup(used);
        if (!orb || !follow || !events || !enable || !disable || !model || !anchor) {
            FLAlertLayer::create("Slam", "Not enough free group IDs.", "OK")->show();
            return;
        }

        auto win = CCDirector::get()->getWinSize();
        auto pos = m_editorLayer->m_objectLayer->convertToNodeSpace({ win.width / 2, win.height / 2 });
        float x = std::floor(pos.x / 30) * 30 + 15;
        float y = 75; // portal standing on the ground

        auto target = [](int g) { return fmt::format(",51,{}", g); };
        auto group = [](int g) { return fmt::format(",57,{}", g); };
        std::string s;

        // ---- entry ----
        s += obj(12, x, y); // cube portal
        s += ring(x, y);
        // invisible black orb
        s += obj(1330, x, y + 210, group(orb) + ",135,1,32,1.5");
        s += trigger(1049, x - 15, y + 240, target(orb));              // orb off
        s += trigger(2066, x + 15, y + 240, ",148,0.7");               // higher jumps
        s += trigger(901, x + 15, y + 270,                             // orb to player
            target(orb) + ",100,1,138,1,10,0");
        s += trigger(901, x + 16, y + 270,                             // orb follows
            target(orb) + ",58,1,59,1,10,9999" + group(follow));
        // jump -> wait a moment -> orb on
        s += trigger(3604, x + 15, y + 300, ",430,12" + target(enable) + group(events));
        // landing or using the orb -> orb off
        s += trigger(3604, x + 15, y + 330, ",430,1.2.3.4.5" + target(disable) + group(events));
        s += trigger(3604, x + 15, y + 360, ",430,8" + target(disable) + group(events));
        s += trigger(1049, x + 15, y + 390,
            target(orb) + ",56,1,62,1,87,1" + group(enable));

        s += trigger(1049, x + 15, y + 420,
            target(orb) + ",62,1,87,1" + group(disable));

        // ---- player model ----
        float cy = y + 210;
        s += obj(211, x, cy, fmt::format(",121,1,135,1,57,{}.{}", model, anchor));
        for (auto const& part : MODEL) {
            s += obj(211, x + part.x, cy + part.y, fmt::format(
                ",121,1,128,{},129,{},6,{},21,{},24,9,25,{},57,{}",
                part.w, part.h, part.r, part.color, part.z, model));
        }
        s += trigger(1049, x - 15, y + 450, target(model));            // hidden until used
        s += trigger(1612, x + 15, y + 450, "");                       // hide icon
        s += trigger(1049, x + 15, y + 480, target(model) + ",56,1");
        s += trigger(901, x + 15, y + 510,
            target(model) + fmt::format(",100,1,138,1,395,{},10,0", anchor));
        s += trigger(901, x + 16, y + 540,
            target(model) + ",58,1,59,1,10,9999" + group(follow));

        // ---- exit ----
        float e = x + 600;
        s += obj(12, e, y);
        s += ring(e, y);
        s += trigger(2066, e + 15, y + 240, ",148,1");
        s += trigger(1616, e + 15, y + 270, target(follow));
        s += trigger(1616, e + 15, y + 300, target(events));
        s += trigger(1049, e + 15, y + 330, target(orb));

        s += trigger(1049, e + 15, y + 360, target(model));
        s += trigger(1613, e + 15, y + 390, "");                       // show icon

        m_editorLayer->createObjectsFromString(s, false, false);
        FLAlertLayer::create("Slam",
            "Placed the entry portal, with the exit 20 blocks to the right.", "OK")->show();
    }
};
