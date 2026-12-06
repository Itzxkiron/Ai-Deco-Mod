#pragma once
#include <Geode/Geode.hpp>
#include <functional>
#include <string>
#include <vector>

// A one-time catalog of what every decoration object looks like.
// Contact sheets of the real sprites are rendered, sent to a vision model once,
// and the returned descriptions + sizes are cached in the mod's save folder.
namespace catalog {
	struct Entry {
		float w = 1.f;      // size in blocks
		float h = 1.f;
		std::string tags;   // short description from the vision model
	};

	struct Progress {
		size_t done = 0;
		size_t total = 0;
		std::string status;
	};

	// Every object ID GD classifies as pure decoration (scanned once).
	std::vector<int> const& decorationIDs();

	bool isComplete();               // catalog built for this GD version
	size_t taggedCount();
	size_t totalCount();
	Entry const* find(int id);       // nullptr if the ID has no entry
	std::string promptText();        // "id|WxH|tags" lines for the model

	bool isBuilding();
	// Resumable: IDs already cataloged are skipped. Callbacks run on the main thread.
	void build(std::function<void(Progress)> onProgress, std::function<void(bool, std::string)> onDone);
	void cancel();
}
