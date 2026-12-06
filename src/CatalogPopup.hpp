#pragma once
#include <Geode/Geode.hpp>
#include <functional>

using namespace geode::prelude;

// Builds (or resumes) the sprite catalog with a purple progress bar.
class CatalogPopup : public geode::Popup {
protected:
	std::function<void()> m_onFinished;
	CCScale9Sprite* m_fill = nullptr;
	CCLabelBMFont* m_status = nullptr;
	CCLabelBMFont* m_btnLabel = nullptr;
	bool m_running = false;

	bool init(std::function<void()> onFinished);
	void onToggle(CCObject*);
	void onClose(CCObject*) override;
	void setProgress(size_t done, size_t total);
	void setStatus(std::string const& text, ccColor3B color);
	void setButton(char const* text);

public:
	static CatalogPopup* create(std::function<void()> onFinished);
};
