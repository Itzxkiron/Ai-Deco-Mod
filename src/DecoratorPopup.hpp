#pragma once
#include <Geode/Geode.hpp>
#include <functional>
#include <vector>
#include "Decorator.hpp"

using namespace geode::prelude;

class DecoratorPopup : public geode::Popup {
protected:
	Ref<LevelEditorLayer> m_editor;
	TextInput* m_input = nullptr;
	CCLabelBMFont* m_status = nullptr;
	CCLabelBMFont* m_densityLabel = nullptr;
	CCLabelBMFont* m_catalogLabel = nullptr;
	std::vector<CCScale9Sprite*> m_chipBGs;
	decorator::Density m_density = decorator::Density::Normal;
	int m_theme = -1; // index into kDecorThemes, or -1 for none
	bool m_busy = false;
	// Set when there is no open editor yet (e.g. opened from a downloaded level's page).
	std::function<void(decorator::Request)> m_onSend;

	bool init(LevelEditorLayer* editor, std::function<void(decorator::Request)> onSend);
	void onDecorate(CCObject*);
	void onDensity(CCObject*);
	void onTheme(CCObject*);
	void onCatalog(CCObject*);
	void refreshCatalogLabel();
	void refreshChips();
	void setStatus(std::string const& text, ccColor3B color);

public:
	// editor may be null if onSend is provided; onSend then receives the request
	// instead of the decoration starting immediately.
	static DecoratorPopup* create(LevelEditorLayer* editor, std::function<void(decorator::Request)> onSend = nullptr);
};
