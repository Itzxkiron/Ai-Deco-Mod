#pragma once
#include <Geode/Geode.hpp>
#include <functional>
#include "Decorator.hpp"

using namespace geode::prelude;

// The "please wait" screen: shows what the AI found in the level, its plan,
// and which step it's on. Modal, so the player waits while it works.
class StudioPopup : public geode::Popup {
protected:
	std::function<void()> m_onCancel;
	CCLabelBMFont* m_info = nullptr;
	CCLabelBMFont* m_plan = nullptr;
	CCLabelBMFont* m_time = nullptr;
	CCLabelBMFont* m_btnLabel = nullptr;
	std::array<CCLabelBMFont*, 4> m_rows {};
	CCScale9Sprite* m_fill = nullptr;
	int m_stage = -1;
	float m_elapsed = 0.f;
	float m_stageStart = 0.f;
	bool m_end = false;
	bool m_error = false;

	bool init(std::function<void()> onCancel);
	void tick(float dt);
	void refreshRows();
	void updateBar();
	void onCancelBtn(CCObject*);
	void onClose(CCObject*) override;

public:
	static StudioPopup* create(std::function<void()> onCancel);

	void setStage(decorator::Stage stage, std::string const& detail);
	void showError(std::string const& message);
	void finishAndClose();
};
