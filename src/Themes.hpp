#pragma once
#include <array>

// A preset the player can pick in the popup.
//  label  - short text on the chip
//  prompt - fills the text box (the player can still edit it)
//  guide  - extra style direction sent to the model: composition, scale,
//           rotation and color-channel habits that define the look
struct DecorTheme {
	char const* label;
	char const* prompt;
	char const* guide;
};

inline constexpr std::array<DecorTheme, 10> kDecorThemes {{
	{
		"Hell",
		"An infernal hellscape of jagged rock, chains, skulls and embers",
		"Heavy, oppressive and dark. Pack dense clusters along the ground and the top of the level. "
		"Use tall jagged silhouettes (scale 1.0-2.5) with sharp, uneven rotations. Scatter small ember-like "
		"pieces (scale 0.4-0.8) rising through the middle. Use color 1 and 2 for hot reds and oranges and "
		"1010 for black silhouettes in front."
	},
	{
		"Space",
		"Deep space with distant stars, planets and drifting asteroids",
		"Mostly empty and airy. Scatter many tiny pieces (scale 0.3-0.6) as stars, mainly in the upper "
		"two thirds. Add a few large, widely spaced planet-like or ring-like shapes (scale 2.0-4.0) in the "
		"far background. Drift a handful of mid-size asteroid shapes with random rotation. Use color 1011 "
		"for stars and 3 or 4 for planets."
	},
	{
		"Dungeon",
		"A stone dungeon with pillars, arches, chains and torches",
		"Structured and symmetrical. Repeat pillar and arch pieces at even intervals (every 4-8 blocks). "
		"Use only rotations of 0, 90, 180 or 270 and keep scale at 1.0 to 1.5. Hang chains from the top "
		"and put torch-like details beside pillars. Keep the palette muted: color 1004 and 1010."
	},
	{
		"Fire",
		"Roaring flames and rising sparks",
		"Vertical, flickering motion. Build flame clusters that start on the ground and climb upward, "
		"with taller pieces in the middle of each cluster. Vary scale from 0.6 to 2.0, keep rotation "
		"within +/-15 degrees, and flip pieces randomly for flicker. Add small spark pieces floating "
		"above. Use color 1 and 2 for orange and yellow."
	},
	{
		"Water",
		"Flowing water with ripples, waves and bubbles",
		"Smooth and horizontal. Lay wave and ripple pieces in flowing bands along the lower third with "
		"gentle repeating spacing. Float small bubble-like pieces (scale 0.3-0.8) upward in loose "
		"columns. Keep rotation within +/-10 degrees. Use color 3 for water blues and 1011 for highlights."
	},
	{
		"Ocean",
		"A deep ocean floor with coral, kelp, fish and light rays",
		"Layered depth. Put kelp and coral clusters on the ground with tall, swaying shapes (scale "
		"1.0-2.5). Drift fish-like shapes in schools of 3-6 at mid-height, all facing the same way. "
		"Rise small bubbles in thin columns, and place a few huge faint silhouettes (scale 3.0+) far "
		"in the background. Use color 3 and 4 for blues and teals, 1011 for light."
	},
	{
		"Galaxy",
		"A swirling galaxy with nebula clouds and star clusters",
		"Spiral and sweeping. Arrange many small star pieces (scale 0.3-0.6) along curved arms that "
		"sweep across the level, denser toward arm centers. Overlay a few large soft nebula shapes "
		"(scale 2.5-4.0) with slow, continuous rotation changes. Mix color 1, 2 and 3 for purples, "
		"blues and pinks, with 1011 for bright star cores."
	},
	{
		"Realistic",
		"Realistic structured scenery with clean, layered architecture",
		"Disciplined and grounded. Keep one consistent ground line. Build repeating modular structures "
		"on a regular grid with rotations only at 0 or 90 degrees and scale locked near 1.0. Create "
		"depth with layers: darker, larger pieces far back and lighter, smaller pieces in front. "
		"Avoid random tilting and chaotic scatter. Use color 1004 and 1010 for shading."
	},
	{
		"Cartoony",
		"A bright, bouncy cartoon world with chunky rounded shapes",
		"Playful and chunky. Favor large rounded pieces (scale 1.2-2.5) with generous spacing and a "
		"gentle tilt of +/-20 degrees, as if bouncing. Group in cheerful clusters of 3 with a big "
		"piece flanked by smaller ones. Use a bright mix of color 1, 2, 3 and 4, and 1011 for "
		"highlights."
	},
	{
		"Goofy",
		"Absolutely ridiculous, chaotic goofy decorations everywhere",
		"Chaos on purpose. Use wildly mixed scales (0.4-3.5), odd rotations at any angle, and random "
		"flips. Repeat a few gag pieces in unexpected spots, such as a giant piece next to a tiny one "
		"or a pile of the same piece stacked slightly off. Mix every allowed color channel. Silly "
		"clashing is the goal, but still stay clear of the gameplay path."
	}
}};
