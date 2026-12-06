#pragma once
#include <Geode/Geode.hpp>

using namespace geode::prelude;

// Purple + light dark blue palette used across the mod's UI.
namespace theme {
	inline const ccColor3B kDeepNavy   {24, 30, 84};     // text fields, deep accents
	inline const ccColor3B kPanelBlue  {48, 66, 150};    // main panel (light dark blue)
	inline const ccColor3B kPurple     {139, 92, 246};   // borders, primary buttons
	inline const ccColor3B kPurpleDark {104, 62, 200};   // secondary buttons
	inline const ccColor3B kPurpleLight{167, 139, 250};  // selected chips
	inline const ccColor3B kLavender   {214, 200, 255};  // text
	inline const ccColor3B kError      {255, 140, 170};  // error text

	// A flat rounded button that can be tinted any color.
	// "square02b_001.png" is a white 9-slice, so setColor gives true colors.
	inline CCScale9Sprite* makeButtonSprite(char const* text, float w, float h, ccColor3B color, float textScale = .55f) {
		auto bg = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
		bg->setContentSize({w, h});
		bg->setColor(color);

		auto label = CCLabelBMFont::create(text, "bigFont.fnt");
		label->limitLabelWidth(w - 16.f, textScale, .2f);
		label->setPosition({w / 2.f, h / 2.f});
		bg->addChild(label);
		return bg;
	}
}
