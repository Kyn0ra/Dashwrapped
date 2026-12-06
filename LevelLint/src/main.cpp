#include <Geode/Geode.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

#include <cmath>
#include <map>
#include <sstream>
#include <tuple>
#include <vector>

using namespace geode::prelude;

namespace {
    struct DuplicateGroup {
        int objectID;
        float x;
        float y;
        int count;
    };

    std::string makeReport(LevelEditorLayer* editor) {
        if (!editor || !editor->m_objects) {
            return "LevelLint could not access the current editor objects.";
        }

        auto objects = editor->m_objects;
        std::map<std::tuple<int, int, int>, int> seen;
        std::vector<DuplicateGroup> duplicates;
        int validObjects = 0;
        std::map<int, int> idCounts;

        for (unsigned int i = 0; i < objects->count(); ++i) {
            auto object = static_cast<GameObject*>(objects->objectAtIndex(i));
            if (!object) continue;

            ++validObjects;
            ++idCounts[object->m_objectID];

            auto pos = object->getPosition();
            auto key = std::make_tuple(
                object->m_objectID,
                static_cast<int>(std::lround(pos.x * 10.f)),
                static_cast<int>(std::lround(pos.y * 10.f))
            );

            auto [it, inserted] = seen.emplace(key, 1);
            if (!inserted) ++it->second;
        }

        for (auto const& [key, count] : seen) {
            if (count < 2) continue;
            auto [id, x10, y10] = key;
            duplicates.push_back({
                id,
                static_cast<float>(x10) / 10.f,
                static_cast<float>(y10) / 10.f,
                count
            });
        }

        std::ostringstream out;
        out << "LEVEL LINT  /  EDITOR CHECK\n\n";
        out << "Objects scanned: " << validObjects << "\n";
        out << "Unique object IDs: " << idCounts.size() << "\n";
        out << "Exact same-ID overlaps: " << duplicates.size() << "\n\n";

        if (duplicates.empty()) {
            out << "No exact same-ID overlaps found. Nice and tidy.";
        } else {
            out << "POSSIBLE DUPLICATES\n";
            int shown = 0;
            for (auto const& item : duplicates) {
                if (shown == 10) break;
                ++shown;
                out << "ID " << item.objectID
                    << " at (" << item.x << ", " << item.y << ")"
                    << " x" << item.count << "\n";
            }
            if (static_cast<int>(duplicates.size()) > shown) {
                out << "...and " << (duplicates.size() - shown) << " more.\n";
            }
            out << "\nThese are warnings, not automatic deletions. Intentional layering can create overlaps.";
        }

        out << "\n\nLevelLint never changes your level.";
        return out.str();
    }
}

class $modify(LevelLintPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorPauseLayer::init(editorLayer)) return false;

        auto menu = this->getChildByType<CCMenu>(0);
        if (!menu) {
            log::warn("LevelLint: pause menu not found.");
            return true;
        }

        auto sprite = ButtonSprite::create("LINT");
        sprite->setScale(0.75f);

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(LevelLintPauseLayer::onRunLint)
        );
        button->setID("levellint-run"_spr);
        menu->addChild(button);
        menu->updateLayout();

        return true;
    }

    void onRunLint(CCObject*) {
        auto report = makeReport(this->m_editorLayer);
        FLAlertLayer::create("LevelLint", report, "Close")->show();
    }
};
