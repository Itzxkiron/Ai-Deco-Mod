#include "DecoratorPopup.hpp"
#include "Theme.hpp"
#include "Themes.hpp"
#include "CatalogPopup.hpp"
#include "SpriteCatalog.hpp"
#include "Studio.hpp"

namespace {
	constexpr float kW = 360.f;
	constexpr float kH = 300.f;

	char const* densityName(decorator::Density d) {
		switch (d) {
			case decorator::Density::Light: return "Density: Light";
			case decorator::Density::Heavy: return "Density: Heavy";
			default: return "Density: Normal";
		}
	}
}

DecoratorPopup* DecoratorPopup::create(LevelEditorLayer* editor, std::function<void(decorator::Request)> onSend) {
	auto ret = new DecoratorPopup();
	if (ret->init(editor, std::move(onSend))) {
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool DecoratorPopup::init(LevelEditorLayer* editor, std::function<void(decorator::Request)> onSend) {
	// "square02b_001.png" is a white 9-slice, so it takes our tint cleanly.
	if (!Popup::init(kW, kH, "square02b_001.png", CCRect{0.f, 0.f, 80.f, 80.f})) return false;
	m_editor = editor;
	m_onSend = std::move(onSend);

	// Light dark blue panel with a purple border.
	if (m_bgSprite) m_bgSprite->setColor(theme::kPanelBlue);
	auto border = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	border->setContentSize({kW + 8.f, kH + 8.f});
	border->setColor(theme::kPurple);
	border->setZOrder(-2);
	m_mainLayer->addChildAtPosition(border, Anchor::Center);

	auto title = CCLabelBMFont::create("AI Decorator", "bigFont.fnt");
	title->setColor(theme::kLavender);
	title->setScale(.7f);
	m_mainLayer->addChildAtPosition(title, Anchor::Top, {0.f, -24.f});

	auto info = CCLabelBMFont::create(
		editor ? "Pick a theme or describe your own vibe."
		       : "Pick a theme or describe your vibe. The level is copied to your editor first.",
		"chatFont.fnt"
	);
	info->setColor(theme::kLavender);
	info->limitLabelWidth(kW - 40.f, .7f, .3f);
	m_mainLayer->addChildAtPosition(info, Anchor::Center, {0.f, 92.f});

	// 10 preset theme chips in two rows of five.
	constexpr float kChipW = 64.f;
	constexpr float kChipH = 26.f;
	constexpr float kChipGap = 68.f;
	for (int i = 0; i < static_cast<int>(kDecorThemes.size()); i++) {
		auto spr = theme::makeButtonSprite(kDecorThemes[i].label, kChipW, kChipH, theme::kPurpleDark, .36f);
		m_chipBGs.push_back(spr);

		auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(DecoratorPopup::onTheme));
		btn->setTag(i);

		int col = i % 5;
		int row = i / 5;
		float x = (col - 2) * kChipGap;
		float y = 62.f - row * 32.f;
		m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {x, y});
	}

	m_input = TextInput::create(300.f, "e.g. neon cyberpunk city at night", "chatFont.fnt");
	m_input->setMaxCharCount(160);
	if (auto bg = m_input->getBGSprite()) bg->setColor(theme::kDeepNavy);
	m_mainLayer->addChildAtPosition(m_input, Anchor::Center, {0.f, -4.f});

	// Density cycle + sprite catalog buttons, side by side (secondary, darker purple).
	auto densitySpr = theme::makeButtonSprite(densityName(m_density), 150.f, 30.f, theme::kPurpleDark, .45f);
	auto densityBtn = CCMenuItemSpriteExtra::create(densitySpr, this, menu_selector(DecoratorPopup::onDensity));
	m_densityLabel = static_cast<CCLabelBMFont*>(densitySpr->getChildren()->objectAtIndex(0));
	m_buttonMenu->addChildAtPosition(densityBtn, Anchor::Center, {-82.f, -42.f});

	auto catalogSpr = theme::makeButtonSprite("Sprites", 150.f, 30.f, theme::kPurpleDark, .45f);
	auto catalogBtn = CCMenuItemSpriteExtra::create(catalogSpr, this, menu_selector(DecoratorPopup::onCatalog));
	m_catalogLabel = static_cast<CCLabelBMFont*>(catalogSpr->getChildren()->objectAtIndex(0));
	m_buttonMenu->addChildAtPosition(catalogBtn, Anchor::Center, {82.f, -42.f});
	this->refreshCatalogLabel();

	// Primary action (bright purple).
	auto goSpr = theme::makeButtonSprite("Send", 170.f, 38.f, theme::kPurple, .65f);
	auto goBtn = CCMenuItemSpriteExtra::create(goSpr, this, menu_selector(DecoratorPopup::onDecorate));
	m_buttonMenu->addChildAtPosition(goBtn, Anchor::Center, {0.f, -84.f});

	m_status = CCLabelBMFont::create("", "chatFont.fnt");
	m_status->setColor(theme::kLavender);
	m_mainLayer->addChildAtPosition(m_status, Anchor::Bottom, {0.f, 20.f});

	this->refreshChips();
	return true;
}

void DecoratorPopup::refreshChips() {
	for (int i = 0; i < static_cast<int>(m_chipBGs.size()); i++) {
		m_chipBGs[i]->setColor(i == m_theme ? theme::kPurpleLight : theme::kPurpleDark);
	}
}

void DecoratorPopup::setStatus(std::string const& text, ccColor3B color) {
	m_status->setString(text.c_str());
	m_status->limitLabelWidth(kW - 30.f, .7f, .3f);
	m_status->setColor(color);
}

void DecoratorPopup::onTheme(CCObject* sender) {
	if (m_busy) return;
	int idx = static_cast<CCNode*>(sender)->getTag();

	// Tapping the selected chip again clears the theme.
	if (idx == m_theme) {
		m_theme = -1;
		this->refreshChips();
		this->setStatus("", theme::kLavender);
		return;
	}

	m_theme = idx;
	m_input->setString(kDecorThemes[idx].prompt);
	this->refreshChips();
	this->setStatus(fmt::format("Theme: {}", kDecorThemes[idx].label), theme::kLavender);
}

void DecoratorPopup::refreshCatalogLabel() {
	char const* text = "Sprites: Build";
	if (catalog::isComplete()) text = "Sprites: Ready";
	else if (catalog::taggedCount() > 0) text = "Sprites: Resume";
	m_catalogLabel->setString(text);
	m_catalogLabel->limitLabelWidth(134.f, .45f, .2f);
}

void DecoratorPopup::onCatalog(CCObject*) {
	if (m_busy) return;
	WeakRef<DecoratorPopup> weak = this;
	CatalogPopup::create([weak] {
		if (auto self = weak.lock()) self->refreshCatalogLabel();
	})->show();
}

void DecoratorPopup::onDensity(CCObject*) {
	if (m_busy) return;
	using D = decorator::Density;
	m_density = m_density == D::Light ? D::Normal : (m_density == D::Normal ? D::Heavy : D::Light);
	m_densityLabel->setString(densityName(m_density));
	m_densityLabel->limitLabelWidth(134.f, .45f, .2f);
}

void DecoratorPopup::onDecorate(CCObject*) {
	if (m_busy) return;

	std::string prompt = m_input->getString();
	std::string guide;
	if (m_theme >= 0) {
		guide = kDecorThemes[m_theme].guide;
		if (prompt.empty()) prompt = kDecorThemes[m_theme].prompt;
	}

	if (prompt.empty()) {
		this->setStatus("Pick a theme or type a prompt first!", theme::kError);
		return;
	}

	decorator::Request req;
	req.prompt = prompt;
	req.styleGuide = guide;
	req.density = m_density;

	// Hand off: the wait screen and preview take over from here.
	if (m_onSend) {
		m_onSend(std::move(req));
	} else {
		studio::start(m_editor, std::move(req));
	}
	this->onClose(nullptr);
}
