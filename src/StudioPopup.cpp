#include "StudioPopup.hpp"
#include "Theme.hpp"

namespace {
	constexpr float kW = 360.f;
	constexpr float kH = 280.f;
	constexpr float kBarW = 300.f;
	constexpr float kBarH = 12.f;

	constexpr std::array<char const*, 4> kRowNames {
		"Reading your level", "Planning the look", "Decorating", "Placing in the editor"
	};
}

StudioPopup* StudioPopup::create(std::function<void()> onCancel) {
	auto ret = new StudioPopup();
	if (ret->init(std::move(onCancel))) {
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool StudioPopup::init(std::function<void()> onCancel) {
	if (!Popup::init(kW, kH, "square02b_001.png", CCRect{0.f, 0.f, 80.f, 80.f})) return false;
	m_onCancel = std::move(onCancel);

	if (m_bgSprite) m_bgSprite->setColor(theme::kPanelBlue);
	auto border = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	border->setContentSize({kW + 8.f, kH + 8.f});
	border->setColor(theme::kPurple);
	border->setZOrder(-2);
	m_mainLayer->addChildAtPosition(border, Anchor::Center);

	// This screen is "please wait", so there's no X button.
	if (m_closeBtn) m_closeBtn->setVisible(false);

	auto title = CCLabelBMFont::create("AI Studio", "bigFont.fnt");
	title->setColor(theme::kLavender);
	title->setScale(.7f);
	m_mainLayer->addChildAtPosition(title, Anchor::Top, {0.f, -24.f});

	// What the AI found in the level.
	m_info = CCLabelBMFont::create("", "chatFont.fnt");
	m_info->setColor(theme::kLavender);
	m_info->setScale(.6f);
	m_info->setWidth((kW - 40.f) / .6f);
	m_mainLayer->addChildAtPosition(m_info, Anchor::Center, {0.f, 84.f});

	// Stage list.
	for (int i = 0; i < 4; i++) {
		auto row = CCLabelBMFont::create("", "chatFont.fnt");
		row->setAnchorPoint({0.f, .5f});
		row->setScale(.8f);
		m_mainLayer->addChildAtPosition(row, Anchor::Center, {-120.f, 58.f - i * 20.f});
		m_rows[i] = row;
	}

	// The AI's plan.
	m_plan = CCLabelBMFont::create("", "chatFont.fnt");
	m_plan->setColor(theme::kPurpleLight);
	m_plan->setScale(.55f);
	m_plan->setWidth((kW - 40.f) / .55f);
	m_mainLayer->addChildAtPosition(m_plan, Anchor::Center, {0.f, -34.f});

	// Progress bar.
	auto track = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	track->setContentSize({kBarW, kBarH});
	track->setColor(theme::kDeepNavy);
	m_fill = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	m_fill->setColor(theme::kPurple);
	m_fill->setAnchorPoint({0.f, .5f});
	m_fill->setPosition({0.f, kBarH / 2.f});
	m_fill->setContentSize({kBarH, kBarH});
	track->addChild(m_fill);
	m_mainLayer->addChildAtPosition(track, Anchor::Center, {0.f, -70.f});

	m_time = CCLabelBMFont::create("", "chatFont.fnt");
	m_time->setColor(theme::kLavender);
	m_time->setScale(.6f);
	m_mainLayer->addChildAtPosition(m_time, Anchor::Center, {0.f, -86.f});

	auto btnSpr = theme::makeButtonSprite("Cancel", 120.f, 30.f, theme::kPurpleDark, .55f);
	m_btnLabel = static_cast<CCLabelBMFont*>(btnSpr->getChildren()->objectAtIndex(0));
	auto btn = CCMenuItemSpriteExtra::create(btnSpr, this, menu_selector(StudioPopup::onCancelBtn));
	m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {0.f, -112.f});

	this->refreshRows();
	this->updateBar();
	this->schedule(schedule_selector(StudioPopup::tick), 1.f);
	return true;
}

void StudioPopup::refreshRows() {
	for (int i = 0; i < 4; i++) {
		std::string text;
		if (i < m_stage) {
			text = fmt::format("+ {}", kRowNames[i]);
			m_rows[i]->setColor(theme::kPurpleLight);
			m_rows[i]->setOpacity(255);
		} else if (i == m_stage) {
			text = fmt::format("> {}{}", kRowNames[i], m_error ? "" : "...");
			m_rows[i]->setColor(m_error ? theme::kError : ccc3(255, 255, 255));
			m_rows[i]->setOpacity(255);
		} else {
			text = fmt::format("- {}", kRowNames[i]);
			m_rows[i]->setColor(theme::kLavender);
			m_rows[i]->setOpacity(110);
		}
		m_rows[i]->setString(text.c_str());
	}
}

void StudioPopup::updateBar() {
	constexpr float base[4] = {.05f, .15f, .30f, .95f};
	float frac = 0.f;
	if (m_end && !m_error) {
		frac = 1.f;
	} else if (m_stage >= 0) {
		frac = base[m_stage];
		if (m_stage == 2) {
			// Decorating is the long step: creep toward 92% so it visibly moves.
			frac = .30f + .62f * (1.f - std::exp(-(m_elapsed - m_stageStart) / 70.f));
		}
	}
	m_fill->setContentSize({std::max(kBarH, kBarW * frac), kBarH});
}

void StudioPopup::tick(float dt) {
	m_elapsed += dt;
	if (m_error) return;
	int secs = static_cast<int>(m_elapsed);
	m_time->setString(fmt::format("Working... {}:{:02} (this can take a minute or two)", secs / 60, secs % 60).c_str());
	this->updateBar();
}

void StudioPopup::setStage(decorator::Stage stage, std::string const& detail) {
	m_stage = static_cast<int>(stage);
	m_stageStart = m_elapsed;

	if (stage == decorator::Stage::Reading) {
		m_info->setString(detail.c_str());
	} else if (stage == decorator::Stage::Decorating && !detail.empty()) {
		m_plan->setString(detail.c_str());
	}

	this->refreshRows();
	this->updateBar();
}

void StudioPopup::showError(std::string const& message) {
	m_error = true;
	m_end = true; // nothing is in flight anymore
	this->refreshRows();
	m_time->setString(message.c_str());
	m_time->limitLabelWidth(kW - 30.f, .6f, .3f);
	m_time->setColor(theme::kError);
	m_btnLabel->setString("Close");
}

void StudioPopup::finishAndClose() {
	m_end = true;
	this->updateBar();
	this->onClose(nullptr);
}

void StudioPopup::onCancelBtn(CCObject*) {
	this->onClose(nullptr);
}

void StudioPopup::onClose(CCObject* sender) {
	if (!m_end && m_onCancel) m_onCancel();
	Popup::onClose(sender);
}
