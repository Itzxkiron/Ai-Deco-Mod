#pragma once
#include <Geode/Geode.hpp>
#include <functional>
#include <string>
#include <vector>

namespace decorator {
	enum class Density { Light, Normal, Heavy };
	enum class Stage { Reading, Planning, Decorating, Placing };

	struct Request {
		std::string prompt;
		std::string styleGuide;               // optional, from a preset theme
		Density density = Density::Normal;
		std::string feedback;                 // "change this" notes from the preview step
	};

	struct Result {
		bool ok = false;
		std::string message;
		int placed = 0;
		std::vector<geode::Ref<GameObject>> objects; // what was placed, so it can be undone
	};

	// Reads the level, plans, asks the model for decoration and places it in the editor.
	// onStage fires as each stage begins (detail: analysis text for Reading, the plan for
	// Decorating, otherwise empty). Both callbacks run on the main thread.
	// Nothing fires after cancel().
	void run(
		LevelEditorLayer* editor, Request req,
		std::function<void(Stage, std::string)> onStage,
		std::function<void(Result)> done
	);
	void cancel();

	// Removes a previous result's objects and (if nothing else was recorded since) its undo entry.
	void removeObjects(LevelEditorLayer* editor, Result const& result, size_t undoBefore);
}
