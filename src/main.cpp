#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

#include "DecoratorPopup.hpp"
#include "Studio.hpp"
#include "Theme.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Inside the editor: pause menu button (works on your own levels).
// ---------------------------------------------------------------------------
class $modify(PDEditorPauseLayer, EditorPauseLayer) {
	void customSetup() {
		EditorPauseLayer::customSetup();

		auto win = CCDirector::get()->getWinSize();

		auto menu = CCMenu::create();
		menu->setID("ai-decorate-menu"_spr);
		menu->setPosition({0.f, 0.f});

		auto spr = theme::makeButtonSprite("AI Decorate", 120.f, 32.f, theme::kPurple, .5f);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(PDEditorPauseLayer::onAIDecorate));
		btn->setID("ai-decorate-button"_spr);
		btn->setPosition({win.width - 80.f, 40.f});

		menu->addChild(btn);
		this->addChild(menu);
	}

	void onAIDecorate(CCObject*) {
		DecoratorPopup::create(m_editorLayer)->show();
	}
};

// ---------------------------------------------------------------------------
// Downloaded levels: the level has to be downloaded (and copyable) first.
// The game's own copy flow does the copying, so its copy rules are respected.
// ---------------------------------------------------------------------------
class $modify(PDLevelInfoLayer, LevelInfoLayer) {
	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) return false;

		auto win = CCDirector::get()->getWinSize();

		auto menu = CCMenu::create();
		menu->setID("ai-decorate-menu"_spr);
		menu->setPosition({0.f, 0.f});

		auto spr = theme::makeButtonSprite("AI Decorate", 120.f, 32.f, theme::kPurple, .5f);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(PDLevelInfoLayer::onAIDecorate));
		btn->setID("ai-decorate-button"_spr);
		btn->setPosition({win.width - 80.f, 30.f}); // adjust if it overlaps another button

		menu->addChild(btn);
		this->addChild(menu);
		return true;
	}

	void onAIDecorate(CCObject*) {
		if (m_level->m_levelString.empty()) {
			FLAlertLayer::create(
				"Download first",
				"Download this level first, then press AI Decorate again.",
				"OK"
			)->show();
			return;
		}

		// GD only offers the copy button when the creator allows copies.
		if (!m_cloneBtn || !m_cloneBtn->isVisible()) {
			FLAlertLayer::create(
				"Can't edit this level",
				"The creator hasn't allowed copies of this level, so AI Decorate can't edit it.",
				"OK"
			)->show();
			return;
		}

		WeakRef<LevelInfoLayer> weak = static_cast<LevelInfoLayer*>(this);
		DecoratorPopup::create(nullptr, [weak](decorator::Request req) {
			studio::setPending(std::move(req));
			// GD asks "copy this level?"; once confirmed, the copy opens and
			// the hooks below start decorating it.
			if (auto layer = weak.lock()) layer->onClone(nullptr);
		})->show();
	}
};

// After the copy opens on the edit screen, jump straight into the editor.
class $modify(PDEditLevelLayer, EditLevelLayer) {
	bool init(GJGameLevel* level) {
		if (!EditLevelLayer::init(level)) return false;
		if (studio::hasPending()) {
			this->scheduleOnce(schedule_selector(PDEditLevelLayer::openEditorForPending), .3f);
		}
		return true;
	}

	void openEditorForPending(float) {
		CCDirector::get()->replaceScene(
			CCTransitionFade::create(.4f, LevelEditorLayer::scene(m_level, false))
		);
	}
};

// Once the editor has loaded the copied level, start the pending job.
class $modify(PDLevelEditorLayer, LevelEditorLayer) {
	bool init(GJGameLevel* level, bool noUI) {
		if (!LevelEditorLayer::init(level, noUI)) return false;
		if (studio::hasPending()) {
			this->scheduleOnce(schedule_selector(PDLevelEditorLayer::startPending), .8f);
		}
		return true;
	}

	void startPending(float) {
		studio::startPending(this);
	}
};
