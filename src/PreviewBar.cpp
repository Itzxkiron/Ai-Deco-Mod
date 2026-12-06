#include "PreviewBar.hpp"
#include "Studio.hpp"
#include "Theme.hpp"

// ------------------------------------------------------------ PreviewBar

PreviewBar* PreviewBar::create(int placed) {
	auto ret = new PreviewBar();
	if (ret->init(placed)) {
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool PreviewBar::init(int placed) {
	if (!CCNode::init()) return false;

	constexpr float kW = 340.f;
	constexpr float kH = 66.f;

	auto win = CCDirector::get()->getWinSize();
	this->setPosition({win.width / 2.f, win.height - kH / 2.f - 14.f});

	auto border = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	border->setContentSize({kW + 6.f, kH + 6.f});
	border->setColor(theme::kPurple);
	this->addChild(border, -2);

	auto panel = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	panel->setContentSize({kW, kH});
	panel->setColor(theme::kPanelBlue);
	this->addChild(panel, -1);

	auto label = CCLabelBMFont::create(
		fmt::format("Preview: {} objects placed. Look around, then pick!", placed).c_str(),
		"chatFont.fnt"
	);
	label->setColor(theme::kLavender);
	label->limitLabelWidth(kW - 20.f, .75f, .3f);
	label->setPosition({0.f, 20.f});
	this->addChild(label);

	auto menu = CCMenu::create();
	menu->setPosition({0.f, 0.f});
	this->addChild(menu);

	auto add = [&](char const* text, ccColor3B color, float x, SEL_MenuHandler handler) {
		auto spr = theme::makeButtonSprite(text, 100.f, 28.f, color, .45f);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, handler);
		btn->setPosition({x, -12.f});
		menu->addChild(btn);
	};
	add("Love it", theme::kPurple, -108.f, menu_selector(PreviewBar::onKeep));
	add("Change it", theme::kPurpleDark, 0.f, menu_selector(PreviewBar::onChange));
	add("Not for me", theme::kPurpleDark, 108.f, menu_selector(PreviewBar::onDiscard));

	return true;
}

void PreviewBar::onKeep(CCObject*) { studio::keep(); }
void PreviewBar::onChange(CCObject*) { studio::askChange(); }
void PreviewBar::onDiscard(CCObject*) { studio::discard(); }

// --------------------------------------------------------- FeedbackPopup

FeedbackPopup* FeedbackPopup::create(std::function<void(std::string)> onSubmit) {
	auto ret = new FeedbackPopup();
	if (ret->init(std::move(onSubmit))) {
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool FeedbackPopup::init(std::function<void(std::string)> onSubmit) {
	constexpr float kW = 340.f;
	constexpr float kH = 170.f;
	if (!Popup::init(kW, kH, "square02b_001.png", CCRect{0.f, 0.f, 80.f, 80.f})) return false;
	m_onSubmit = std::move(onSubmit);

	if (m_bgSprite) m_bgSprite->setColor(theme::kPanelBlue);
	auto border = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	border->setContentSize({kW + 8.f, kH + 8.f});
	border->setColor(theme::kPurple);
	border->setZOrder(-2);
	m_mainLayer->addChildAtPosition(border, Anchor::Center);

	auto title = CCLabelBMFont::create("What should change?", "bigFont.fnt");
	title->setColor(theme::kLavender);
	title->setScale(.6f);
	m_mainLayer->addChildAtPosition(title, Anchor::Top, {0.f, -24.f});

	m_input = TextInput::create(300.f, "e.g. more lava, less clutter near the end", "chatFont.fnt");
	m_input->setMaxCharCount(200);
	if (auto bg = m_input->getBGSprite()) bg->setColor(theme::kDeepNavy);
	m_mainLayer->addChildAtPosition(m_input, Anchor::Center, {0.f, 8.f});

	auto btnSpr = theme::makeButtonSprite("Redo", 140.f, 34.f, theme::kPurple, .6f);
	auto btn = CCMenuItemSpriteExtra::create(btnSpr, this, menu_selector(FeedbackPopup::onRedo));
	m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {0.f, -40.f});

	m_status = CCLabelBMFont::create("", "chatFont.fnt");
	m_status->setColor(theme::kError);
	m_mainLayer->addChildAtPosition(m_status, Anchor::Bottom, {0.f, 16.f});
	return true;
}

void FeedbackPopup::onRedo(CCObject*) {
	std::string text = m_input->getString();
	if (text.empty()) {
		m_status->setString("Tell it what to change first!");
		return;
	}
	auto cb = m_onSubmit;
	this->onClose(nullptr);
	if (cb) cb(std::move(text));
}
