#include "SpriteCatalog.hpp"

#include <Geode/utils/async.hpp>
#include <Geode/utils/base64.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>

using namespace geode::prelude;

namespace catalog {

// ---------------------------------------------------------------- IDs

std::vector<int> const& decorationIDs() {
	static std::vector<int> ids;
	static bool built = false;
	if (!built) {
		built = true;
		for (int id = 1; id <= 2100; ++id) {
			auto obj = GameObject::createWithKey(id);
			if (obj && obj->m_objectType == GameObjectType::Decoration) {
				ids.push_back(id);
			}
		}
		log::info("Found {} decoration object IDs", ids.size());
	}
	return ids;
}

namespace {

	constexpr int kCols = 8;
	constexpr size_t kPerSheet = 64;

	std::unordered_map<int, Entry> g_entries;
	bool g_loaded = false;
	bool g_complete = false;
	int g_gen = 0; // bumps on every build/cancel so stale deferred steps are ignored
	async::TaskHolder<web::WebResponse> g_task;

	struct BuildState {
		std::vector<int> todo;
		size_t next = 0;
		int retries = 0;
		size_t skippedSheets = 0;
		bool running = false;
		bool cancelled = false;
		std::function<void(Progress)> onProgress;
		std::function<void(bool, std::string)> onDone;
	};
	BuildState g_build;

	float roundHalf(float v) {
		return std::round(v * 2.f) / 2.f;
	}

	// The cache is only valid for this GD version and this exact set of IDs.
	std::string cacheKey() {
		auto const& ids = decorationIDs();
		unsigned long long sum = 0;
		for (int id : ids) sum = sum * 131ull + static_cast<unsigned long long>(id);
		return fmt::format("{}:{}:{}", GEODE_GD_VERSION_STRING, ids.size(), sum);
	}

	std::filesystem::path cachePath() {
		return Mod::get()->getSaveDir() / "sprite-catalog.json";
	}

	void load() {
		if (g_loaded) return;
		g_loaded = true;

		auto str = file::readString(cachePath());
		if (!str) return;
		auto parsed = matjson::parse(str.unwrap());
		if (!parsed) return;
		auto const& root = parsed.unwrap();
		if (root["key"].asString().unwrapOr("") != cacheKey()) return;

		g_complete = root["complete"].asBool().unwrapOr(false);
		if (auto rows = root["entries"].asArray()) {
			for (auto const& row : rows.unwrap()) {
				auto r = row.asArray();
				if (!r || r.unwrap().size() < 4) continue;
				auto const& v = r.unwrap();
				Entry e;
				e.w = static_cast<float>(v[1].asDouble().unwrapOr(1));
				e.h = static_cast<float>(v[2].asDouble().unwrapOr(1));
				e.tags = v[3].asString().unwrapOr("");
				g_entries[static_cast<int>(v[0].asInt().unwrapOr(0))] = std::move(e);
			}
		}
	}

	void save(bool complete) {
		std::vector<matjson::Value> rows;
		rows.reserve(g_entries.size());
		for (auto const& [id, e] : g_entries) {
			rows.push_back(matjson::Value(std::vector<matjson::Value>{
				matjson::Value(id), matjson::Value(e.w), matjson::Value(e.h), matjson::Value(e.tags)
			}));
		}
		auto root = matjson::makeObject({
			{"key", cacheKey()},
			{"complete", complete},
			{"entries", matjson::Value(std::move(rows))}
		});
		(void)file::writeString(cachePath(), root.dump(matjson::NO_INDENTATION));
	}

	// Draws up to 64 decoration sprites into a grid, each with its ID printed under it,
	// and returns the sheet as a base64 PNG (empty on failure). Also records sizes.
	std::string renderSheet(std::vector<int> const& ids, std::unordered_map<int, std::pair<float, float>>& sizes) {
		// Always aim for a ~1024px sheet regardless of GD's texture quality.
		float sf = CCDirector::get()->getContentScaleFactor();
		float pts = 1024.f / sf;
		float cell = pts / kCols;

		auto rt = CCRenderTexture::create(static_cast<int>(pts), static_cast<int>(pts));
		if (!rt) return "";

		rt->beginWithClear(.52f, .52f, .58f, 1.f); // mid grey-blue: white and black sprites both show

		for (size_t i = 0; i < ids.size(); i++) {
			float cx = (static_cast<int>(i) % kCols + .5f) * cell;
			float top = pts - (static_cast<int>(i) / kCols) * cell;

			if (auto obj = GameObject::createWithKey(ids[i])) {
				obj->setVisible(true);
				auto cs = obj->getContentSize();
				sizes[ids[i]] = {
					std::max(.5f, roundHalf(cs.width / 30.f)),
					std::max(.5f, roundHalf(cs.height / 30.f))
				};

				float biggest = std::max(cs.width, cs.height);
				float s = biggest > 0.f ? std::min(1.f, cell * .62f / biggest) : 1.f;
				obj->setScale(s);
				obj->setPosition({cx, top - cell * .42f});
				obj->visit();
			}

			auto label = CCLabelBMFont::create(std::to_string(ids[i]).c_str(), "chatFont.fnt");
			label->limitLabelWidth(cell - 3.f, .8f, .2f);
			label->setPosition({cx, top - cell + cell * .13f});
			label->visit();
		}

		rt->end();

		auto img = rt->newCCImage(true);
		if (!img) return "";
		auto path = Mod::get()->getSaveDir() / "sheet.png";
		bool saved = img->saveToFile(utils::string::pathToString(path).c_str(), true);
		img->release();
		if (!saved) return "";

		auto bytes = file::readBinary(path);
		std::error_code ec;
		std::filesystem::remove(path, ec);
		if (!bytes) return "";
		return utils::base64::encode(bytes.unwrap());
	}

	std::string tagSystemPrompt() {
		return
			"You catalog Geometry Dash decoration objects. The image is a grid of 8 columns by 8 rows. "
			"Each cell shows one object sprite with its numeric object ID printed at the bottom of the cell. "
			"Cells are in reading order (left to right, top to bottom).\n"
			"Reply with ONLY a JSON object mapping each object ID (as a string) to a description of at most "
			"6 short comma-separated words covering: what it looks like (motif or material), how it is "
			"oriented or attaches (e.g. hangs down, grows up, symmetric, points right), and whether it is a "
			"solid shape, outline, glow or small detail. "
			"Omit cells that are empty or unreadable. No prose, no markdown.";
	}

	std::string extractText(web::WebResponse& res) {
		std::string text;
		auto json = res.json();
		if (!json) return text;
		if (auto blocks = json.unwrap()["content"].asArray()) {
			for (auto const& block : blocks.unwrap()) {
				if (block["type"].asString().unwrapOr("") == "text") {
					text += block["text"].asString().unwrapOr("");
				}
			}
		}
		return text;
	}

	void step();

	void deferStep() {
		int gen = g_gen;
		queueInMainThread([gen] {
			if (gen == g_gen) step();
		});
	}

	void finish(bool ok, std::string msg) {
		g_build.running = false;
		auto cb = std::move(g_build.onDone);
		g_build.onProgress = nullptr;
		g_build.onDone = nullptr;
		if (cb) cb(ok, std::move(msg));
	}

	void report(std::string status) {
		if (!g_build.onProgress) return;
		size_t all = decorationIDs().size();
		size_t processed = (all - g_build.todo.size()) + g_build.next;
		g_build.onProgress({processed, all, std::move(status)});
	}

	void step() {
		if (!g_build.running) return;
		if (g_build.cancelled) return finish(false, "Cancelled. Progress is saved.");

		size_t total = g_build.todo.size();
		if (g_build.next >= total) {
			bool complete = g_build.skippedSheets == 0;
			g_complete = complete;
			save(complete);
			return finish(
				complete,
				complete
					? fmt::format("Catalog ready: {} objects.", g_entries.size())
					: fmt::format("{} sheet(s) failed. Press Resume to retry.", g_build.skippedSheets)
			);
		}

		size_t end = std::min(g_build.next + kPerSheet, total);
		size_t sheet = g_build.next / kPerSheet + 1;
		size_t sheets = (total + kPerSheet - 1) / kPerSheet;
		report(fmt::format("Scanning sheet {} of {}...", sheet, sheets));

		std::vector<int> ids(g_build.todo.begin() + g_build.next, g_build.todo.begin() + end);
		std::unordered_map<int, std::pair<float, float>> sizes;
		auto b64 = renderSheet(ids, sizes);
		if (b64.empty()) {
			g_build.skippedSheets++;
			g_build.next = end;
			return deferStep();
		}

		std::string idList = "Object IDs on this sheet in reading order: ";
		for (size_t i = 0; i < ids.size(); i++) {
			if (i) idList += ", ";
			idList += std::to_string(ids[i]);
		}

		auto content = std::vector<matjson::Value>{
			matjson::makeObject({
				{"type", "image"},
				{"source", matjson::makeObject({
					{"type", "base64"},
					{"media_type", "image/png"},
					{"data", b64}
				})}
			}),
			matjson::makeObject({{"type", "text"}, {"text", idList}})
		};

		auto body = matjson::makeObject({
			{"model", Mod::get()->getSettingValue<std::string>("catalog-model")},
			{"max_tokens", 4000},
			{"system", tagSystemPrompt()},
			{"messages", matjson::Value(std::vector<matjson::Value>{
				matjson::makeObject({
					{"role", "user"},
					{"content", matjson::Value(std::move(content))}
				})
			})}
		});

		auto req = web::WebRequest();
		req.header("x-api-key", Mod::get()->getSettingValue<std::string>("api-key"));
		req.header("anthropic-version", "2023-06-01");
		req.header("content-type", "application/json");
		req.bodyJSON(body);
		req.timeout(std::chrono::seconds(180));

		g_task.spawn(
			req.post(Mod::get()->getSettingValue<std::string>("api-url")),
			[ids = std::move(ids), sizes = std::move(sizes), end](web::WebResponse res) mutable {
				if (!g_build.running || g_build.cancelled) return;

				if (!res.ok()) {
					int code = res.code();
					bool transient = code == 0 || code == 429 || code >= 500;
					if (transient && g_build.retries < 2) {
						g_build.retries++;
						return deferStep(); // retry the same sheet
					}
					std::string hint = (code == 401) ? " (check your API key)" : "";
					return finish(false, fmt::format("Request failed: HTTP {}{}. Progress is saved.", code, hint));
				}

				auto text = extractText(res);
				auto first = text.find('{');
				auto last = text.rfind('}');
				matjson::Value parsed;
				bool parsedOk = false;
				if (first != std::string::npos && last != std::string::npos && last > first) {
					auto p = matjson::parse(std::string_view(text).substr(first, last - first + 1));
					if (p) {
						parsed = std::move(p.unwrap());
						parsedOk = true;
					}
				}

				if (!parsedOk) {
					if (g_build.retries < 1) {
						g_build.retries++;
						return deferStep();
					}
					g_build.skippedSheets++;
					g_build.next = end;
					g_build.retries = 0;
					return deferStep();
				}

				for (int id : ids) {
					auto key = std::to_string(id);
					if (!parsed.contains(key)) continue;
					auto tags = parsed[key].asString().unwrapOr("");
					if (tags.empty()) continue;

					Entry e;
					e.tags = std::move(tags);
					if (auto it = sizes.find(id); it != sizes.end()) {
						e.w = it->second.first;
						e.h = it->second.second;
					}
					g_entries[id] = std::move(e);
				}

				g_build.next = end;
				g_build.retries = 0;
				save(false); // checkpoint so a cancelled build can resume
				deferStep();
			}
		);
	}
}

// ------------------------------------------------------------ public API

bool isComplete() {
	load();
	return g_complete;
}

size_t taggedCount() {
	load();
	return g_entries.size();
}

size_t totalCount() {
	return decorationIDs().size();
}

Entry const* find(int id) {
	load();
	auto it = g_entries.find(id);
	return it == g_entries.end() ? nullptr : &it->second;
}

std::string promptText() {
	load();
	std::vector<int> ids;
	ids.reserve(g_entries.size());
	for (auto const& [id, _] : g_entries) ids.push_back(id);
	std::sort(ids.begin(), ids.end());

	std::string out;
	for (int id : ids) {
		auto const& e = g_entries[id];
		out += fmt::format("{}|{}x{}|{}\n", id, e.w, e.h, e.tags);
	}
	return out;
}

bool isBuilding() {
	return g_build.running;
}

void build(std::function<void(Progress)> onProgress, std::function<void(bool, std::string)> onDone) {
	if (g_build.running) return;
	load();

	if (Mod::get()->getSettingValue<std::string>("api-key").empty()) {
		return onDone(false, "Add your API key in the mod settings first.");
	}

	g_gen++;
	g_build = BuildState{};
	g_build.running = true;
	g_build.onProgress = std::move(onProgress);
	g_build.onDone = std::move(onDone);

	for (int id : decorationIDs()) {
		if (!g_entries.contains(id)) g_build.todo.push_back(id);
	}

	if (g_build.todo.empty()) {
		g_complete = true;
		save(true);
		return finish(true, fmt::format("Catalog already up to date: {} objects.", g_entries.size()));
	}

	g_complete = false;
	step();
}

void cancel() {
	if (!g_build.running) return;
	g_gen++;
	g_build.cancelled = true;
	g_task.cancel();
	finish(false, "Cancelled. Progress is saved.");
}

}
