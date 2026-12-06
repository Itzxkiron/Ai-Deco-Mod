#pragma once
#include <Geode/Geode.hpp>
#include "Decorator.hpp"

// Orchestrates the whole flow: send -> wait screen -> preview -> keep / change / undo.
namespace studio {
	// Start decorating the open editor level.
	void start(LevelEditorLayer* editor, decorator::Request req);

	// For levels that still have to be copied into the editor first: remember the
	// request, and the editor hook picks it up when the copy opens.
	void setPending(decorator::Request req);
	bool hasPending();
	void clearPending();
	void startPending(LevelEditorLayer* editor);

	// Preview bar actions.
	void keep();
	void askChange();
	void discard();

	void cancel();
}
