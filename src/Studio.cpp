#include "Studio.hpp"
#include "PreviewBar.hpp"
#include "StudioPopup.hpp"

#include <chrono>
#include <optional>

using namespace geode::prelude;

namespace studio {
namespace {

	struct State {
		Ref<LevelEditorLayer> editor;
		decorator::Request req;
		decorator::Result last;
		size_t undoBefore = 0;
		WeakRef<StudioPopup> overlay;
		Ref<PreviewBar> bar;
		bool hasPreview = false;
	};
	State g_state;

	std::optional<decorator::Request> g_pending;
	std::chrono::steady_clock::time_point g_pendingAt;

	void clearBar() {
		if (g_state.bar) {
			g_state.bar->removeFromParentAndCleanup(true);
			g_state.bar = nullptr;
		}
		g_state.hasPreview = false;
	}

	// Saves the level the way the editor's own Save button does.
	void saveLevel(LevelEditorLayer* editor) {
		if (auto pause = EditorPauseLayer::create(editor)) pause->saveLevel();
	}

	void showPreview() {
		auto editor = g_state.editor;
		if (!editor || !editor->m_editorUI) return;

		auto bar = PreviewBar::create(g_state.last.placed);
		editor->m_editorUI->addChild(bar, 1000);
		g_state.bar = bar;
		g_state.hasPreview = true;
	}
}

void start(LevelEditorLayer* editor, decorator::Request req) {
	if (!editor) return;

	// A previous preview that was never answered is simply kept.
	clearBar();

	g_state.editor = editor;
	g_state.req = req;
	g_state.last = decorator::Result{};
	g_state.undoBefore = editor->m_undoObjects ? editor->m_undoObjects->count() : 0;

	auto popup = StudioPopup::create([] { cancel(); });
	popup->show();
	g_state.overlay = WeakRef<StudioPopup>(popup);

	decorator::run(
		editor, std::move(req),
		[](decorator::Stage stage, std::string detail) {
			if (auto o = g_state.overlay.lock()) o->setStage(stage, detail);
		},
		[](decorator::Result r) {
			auto o = g_state.overlay.lock();
			if (!r.ok) {
				if (o) o->showError(r.message);
				return;
			}
			g_state.last = std::move(r);
			if (o) o->finishAndClose();
			showPreview();
		}
	);
}

void cancel() {
	decorator::cancel();
}

void keep() {
	auto editor = g_state.editor;
	clearBar();
	if (!editor) return;
	saveLevel(editor);
	Notification::create("Kept and saved your decorated level", NotificationIcon::Success)->show();
}

void discard() {
	auto editor = g_state.editor;
	if (editor) decorator::removeObjects(editor, g_state.last, g_state.undoBefore);
	g_state.last = decorator::Result{};
	clearBar();
	Notification::create("Decoration removed", NotificationIcon::Info)->show();
}

void askChange() {
	FeedbackPopup::create([](std::string feedback) {
		auto editor = g_state.editor;
		if (!editor) return;

		// Take the old attempt out, then try again with the player's notes.
		decorator::removeObjects(editor, g_state.last, g_state.undoBefore);
		auto req = g_state.req;
		req.feedback = std::move(feedback);
		start(editor, std::move(req));
	})->show();
}

void setPending(decorator::Request req) {
	g_pending = std::move(req);
	g_pendingAt = std::chrono::steady_clock::now();
}

bool hasPending() {
	if (!g_pending) return false;
	// Don't let a stale request fire if the player backed out of the copy.
	if (std::chrono::steady_clock::now() - g_pendingAt > std::chrono::seconds(120)) {
		g_pending.reset();
		return false;
	}
	return true;
}

void clearPending() {
	g_pending.reset();
}

void startPending(LevelEditorLayer* editor) {
	if (!hasPending()) return;
	auto req = *g_pending;
	g_pending.reset();
	start(editor, std::move(req));
}

}
