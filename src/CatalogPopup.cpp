#include "CatalogPopup.hpp"
#include "SpriteCatalog.hpp"
#include "Theme.hpp"

namespace {
	constexpr float kW = 340.f;
	constexpr float kH = 230.f;
	constexpr float kBarW = 280.f;
	constexpr float kBarH = 16.f;
}

CatalogPopup* CatalogPopup::create(std::function<void()> onFinished) {
	auto ret = new CatalogPopup();
	if (ret->init(std::move(onFinished))) {
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool CatalogPopup::init(std::function<void()> onFinished) {
	if (!Popup::init(kW, kH, "square02b_001.png", CCRect{0.f, 0.f, 80.f, 80.f})) return false;
	m_onFinished = std::move(onFinished);

	if (m_bgSprite) m_bgSprite->setColor(theme::kPanelBlue);
	auto border = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	border->setContentSize({kW + 8.f, kH + 8.f});
	border->setColor(theme::kPurple);
	border->setZOrder(-2);
	m_mainLayer->addChildAtPosition(border, Anchor::Center);

	auto title = CCLabelBMFont::create("Sprite Catalog", "bigFont.fnt");
	title->setColor(theme::kLavender);
	title->setScale(.7f);
	m_mainLayer->addChildAtPosition(title, Anchor::Top, {0.f, -24.f});

	auto info = CCLabelBMFont::create(
		"Teaches the AI what every decoration looks like.\nRuns once and costs a small amount of API usage.",
		"chatFont.fnt"
	);
	info->setColor(theme::kLavender);
	info->limitLabelWidth(kW - 40.f, .7f, .3f);
	m_mainLayer->addChildAtPosition(info, Anchor::Center, {0.f, 46.f});

	// Progress bar: navy track with a purple fill.
	auto track = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	track->setContentSize({kBarW, kBarH});
	track->setColor(theme::kDeepNavy);

	m_fill = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
	m_fill->setColor(theme::kPurple);
	m_fill->setAnchorPoint({0.f, .5f});
	m_fill->setPosition({0.f, kBarH / 2.f});
	m_fill->setContentSize({kBarH, kBarH});
	track->addChild(m_fill);
	m_mainLayer->addChildAtPosition(track, Anchor::Center, {0.f, 4.f});

	m_status = CCLabelBMFont::create("", "chatFont.fnt");
	m_status->setColor(theme::kLavender);
	m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -20.f});

	auto btnSpr = theme::makeButtonSprite("Build Catalog", 170.f, 38.f, theme::kPurple, .6f);
	m_btnLabel = static_cast<CCLabelBMFont*>(btnSpr->getChildren()->objectAtIndex(0));
	auto btn = CCMenuItemSpriteExtra::create(btnSpr, this, menu_selector(CatalogPopup::onToggle));
	m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {0.f, -66.f});

	// Initial state from whatever is already cached.
	size_t total = catalog::totalCount();
	size_t tagged = catalog::taggedCount();
	if (catalog::isComplete()) {
		this->setProgress(total, total);
		this->setStatus(fmt::format("Catalog ready ({} objects).", tagged), theme::kLavender);
		this->setButton("Close");
	} else {
		this->setProgress(tagged, total);
		this->setStatus(fmt::format("{} of {} objects cataloged.", tagged, total), theme::kLavender);
		this->setButton(tagged > 0 ? "Resume" : "Build Catalog");
	}

	return true;
}

void CatalogPopup::setProgress(size_t done, size_t total) {
	float frac = total > 0 ? std::clamp(static_cast<float>(done) / static_cast<float>(total), 0.f, 1.f) : 0.f;
	m_fill->setContentSize({std::max(kBarH, kBarW * frac), kBarH});
}

void CatalogPopup::setStatus(std::string const& text, ccColor3B color) {
	m_status->setString(text.c_str());
	m_status->limitLabelWidth(kW - 30.f, .7f, .3f);
	m_status->setColor(color);
}

void CatalogPopup::setButton(char const* text) {
	m_btnLabel->setString(text);
	m_btnLabel->limitLabelWidth(154.f, .6f, .2f);
}

void CatalogPopup::onToggle(CCObject*) {
	if (m_running) {
		catalog::cancel(); // its done-callback restores the button
		return;
	}
	if (catalog::isComplete()) {
		this->onClose(nullptr);
		return;
	}

	m_running = true;
	this->setButton("Cancel");
	this->setStatus("Starting...", theme::kLavender);

	WeakRef<CatalogPopup> weak = this;
	catalog::build(
		[weak](catalog::Progress p) {
			if (auto self = weak.lock()) {
				self->setProgress(p.done, p.total);
				self->setStatus(p.status, theme::kLavender);
			}
		},
		[weak](bool ok, std::string msg) {
			auto self = weak.lock();
			if (!self) return;

			self->m_running = false;
			if (ok) {
				size_t total = catalog::totalCount();
				self->setProgress(total, total);
				self->setStatus(msg, theme::kLavender);
				self->setButton("Close");
				if (self->m_onFinished) self->m_onFinished();
			} else {
				self->setStatus(msg, theme::kError);
				self->setButton(catalog::taggedCount() > 0 ? "Resume" : "Build Catalog");
				if (self->m_onFinished) self->m_onFinished(); // refresh the label on the main popup
			}
		}
	);
}

void CatalogPopup::onClose(CCObject* sender) {
	// Closing mid-build cancels it; progress is checkpointed so it can resume.
	if (m_running) catalog::cancel();
	Popup::onClose(sender);
}
