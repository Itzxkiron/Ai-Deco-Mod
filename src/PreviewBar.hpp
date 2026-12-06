#pragma once
#include <Geode/Geode.hpp>
#include <functional>

using namespace geode::prelude;

// Floating bar shown at the top of the editor once decoration is placed.
// The editor stays fully usable underneath so the player can look around.
class PreviewBar : public CCNode {
protected:
	bool init(int placed);
	void onKeep(CCObject*);
	void onChange(CCObject*);
	void onDiscard(CCObject*);

public:
	static PreviewBar* create(int placed);
};

// Small popup asking what should change, then calls back with the text.
class FeedbackPopup : public geode::Popup {
protected:
	std::function<void(std::string)> m_onSubmit;
	TextInput* m_input = nullptr;
	CCLabelBMFont* m_status = nullptr;

	bool init(std::function<void(std::string)> onSubmit);
	void onRedo(CCObject*);

public:
	static FeedbackPopup* create(std::function<void(std::string)> onSubmit);
};
