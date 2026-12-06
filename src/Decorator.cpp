#include "Decorator.hpp"
#include "SpriteCatalog.hpp"

#include <Geode/utils/async.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <memory>
#include <unordered_set>

using namespace geode::prelude;

namespace decorator {
namespace {

	async::TaskHolder<web::WebResponse> g_planTask;
	async::TaskHolder<web::WebResponse> g_task;
	int g_gen = 0; // bumps on cancel/new run so stale callbacks are ignored

	// Gameplay object in grid units (1 unit = 1 block = 30 editor units).
	struct GP {
		int id;
		float x;
		float y;
	};

	struct Bounds {
		float minX, maxX, minY, maxY;
	};

	struct Job {
		Ref<LevelEditorLayer> editor;
		Request req;
		std::vector<GP> all;
		Bounds b;
		size_t cap;
		std::string analysis;
		std::string key;
		std::function<void(Stage, std::string)> onStage;
		std::function<void(Result)> done;
	};

	Result fail(std::string msg) {
		Result r;
		r.message = std::move(msg);
		return r;
	}

	size_t maxObjects(Density d) {
		switch (d) {
			case Density::Light: return 80;
			case Density::Heavy: return 400;
			default: return 200;
		}
	}

	float roundHalf(float v) {
		return std::round(v * 2.f) / 2.f;
	}

	bool nearGameplay(std::vector<GP> const& gp, float x, float y) {
		auto it = std::lower_bound(gp.begin(), gp.end(), x - .8f, [](GP const& g, float v) {
			return g.x < v;
		});
		for (; it != gp.end() && it->x <= x + .8f; ++it) {
			float dx = it->x - x;
			float dy = it->y - y;
			if (dx * dx + dy * dy < .64f) return true;
		}
		return false;
	}

	std::string decorateSystemPrompt() {
		return
			"You are a Geometry Dash level decorator. You place purely decorative objects around an existing "
			"level so it matches a theme.\n"
			"Coordinates are grid units: 1 unit = 1 block. y=0 is the top of the ground, so the first block row "
			"has its centre at y=0.5. x increases to the right.\n"
			"Rules:\n"
			"1. Only use object IDs from the allowed list.\n"
			"2. Do not cover the player's path. Keep decoration at least 1 block away from the listed gameplay "
			"objects; favour the background, the space above and below the path, and the ground edge.\n"
			"3. Spread decoration across the whole x-range in clusters and rhythms, not a uniform grid.\n"
			"4. Vary rotation (degrees, 0-360) and scale (0.5-2.0) for a natural look.\n"
			"5. Respect the density cap you are given.\n"
			"6. If a catalog is provided (id|size in blocks WxH|description), pick pieces whose description "
			"fits the theme, use the sizes to space pieces so they do not overlap each other, and use the "
			"orientation notes (e.g. hangs down, grows up) to anchor pieces correctly.\n"
			"7. If a plan is provided, follow it. If the player asked for changes to a previous attempt, "
			"apply those changes.\n"
			"Output ONLY a JSON object, no prose and no markdown, in exactly this shape:\n"
			"{\"o\":[[id,x,y,rotation,scale,flip,color],...]}\n"
			"flip is 0 or 1. color is a color channel: 0 (default), 1, 2, 3, 4, 1004, 1010 or 1011.";
	}

	std::string planSystemPrompt() {
		return
			"You are the planning step of a Geometry Dash decoration tool. Reply with exactly 3 short lines, "
			"each starting with '- ' and at most 18 words, describing how you will decorate this level: the "
			"motifs, where they go (ground, ceiling, background, near the path), and how the look changes "
			"along the level. No other text.";
	}

	std::string planUserPrompt(Job const& j) {
		std::string out = fmt::format("Theme / prompt: \"{}\"\n", j.req.prompt);
		if (!j.req.styleGuide.empty()) out += fmt::format("Style notes: {}\n", j.req.styleGuide);
		if (!j.req.feedback.empty()) out += fmt::format("The player wants these changes to the last attempt: {}\n", j.req.feedback);
		out += fmt::format("Level analysis: {}\n", j.analysis);
		return out;
	}

	std::string decorateUserPrompt(Job const& j, std::string const& plan) {
		// Sample so we never send more than ~400 gameplay objects.
		size_t step = std::max<size_t>(1, (j.all.size() + 399) / 400);
		std::string gp;
		for (size_t i = 0; i < j.all.size(); i += step) {
			if (!gp.empty()) gp += ",";
			gp += fmt::format("[{},{},{}]", j.all[i].id, roundHalf(j.all[i].x), roundHalf(j.all[i].y));
		}

		std::string allowed;
		std::string allowedHeader;
		if (catalog::isComplete()) {
			allowedHeader = "Decoration catalog, one per line as id|size in blocks (WxH)|description. "
				"Only use these IDs:";
			allowed = catalog::promptText();
		} else {
			allowedHeader = "Allowed decoration IDs:";
			for (int id : catalog::decorationIDs()) {
				if (!allowed.empty()) allowed += ",";
				allowed += std::to_string(id);
			}
		}

		std::string extra;
		if (!j.req.styleGuide.empty()) {
			extra += fmt::format("Style guide for this theme (follow it closely):\n{}\n\n", j.req.styleGuide);
		}
		if (!plan.empty()) extra += fmt::format("Your plan:\n{}\n\n", plan);
		if (!j.req.feedback.empty()) {
			extra += fmt::format("The player saw a previous attempt and asked for these changes: {}\n\n", j.req.feedback);
		}

		return fmt::format(
			"Theme / prompt: \"{}\"\n\n"
			"{}"
			"Level bounds (grid units): x from {} to {}, y from {} to {}.\n"
			"Density cap: at most {} objects.\n\n"
			"Gameplay objects as [id,x,y], sorted by x ({} sampled of {}):\n[{}]\n\n"
			"{}\n{}\n",
			j.req.prompt, extra,
			roundHalf(j.b.minX), roundHalf(j.b.maxX), roundHalf(j.b.minY), roundHalf(j.b.maxY),
			j.cap, std::min<size_t>(400, j.all.size()), j.all.size(), gp, allowedHeader, allowed
		);
	}

	web::WebRequest makeRequest(
		std::string const& key, std::string const& model, std::string const& system,
		std::string const& user, int maxTokens
	) {
		auto body = matjson::makeObject({
			{"model", model},
			{"max_tokens", maxTokens},
			{"system", system},
			{"messages", matjson::Value(std::vector<matjson::Value>{
				matjson::makeObject({{"role", "user"}, {"content", user}})
			})}
		});
		auto req = web::WebRequest();
		req.header("x-api-key", key);
		req.header("anthropic-version", "2023-06-01");
		req.header("content-type", "application/json");
		req.bodyJSON(body);
		req.timeout(std::chrono::seconds(300));
		return req;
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

	int applyObjects(
		LevelEditorLayer* editor, matjson::Value const& root,
		std::vector<GP> const& gp, Bounds const& b, size_t cap,
		int& skipped, std::vector<Ref<GameObject>>& out
	) {
		auto rows = root["o"].asArray();
		if (!rows) return 0;

		auto const& idVec = catalog::decorationIDs();
		std::unordered_set<int> allowed(idVec.begin(), idVec.end());
		bool hasCatalog = catalog::isComplete();

		auto created = CCArray::create();
		std::vector<std::array<float, 4>> placed; // x, y, w, h in blocks

		for (auto const& row : rows.unwrap()) {
			if (created->count() >= cap) break;

			auto r = row.asArray();
			if (!r || r.unwrap().size() < 3) { skipped++; continue; }
			auto const& v = r.unwrap();

			int id = static_cast<int>(v[0].asInt().unwrapOr(0));
			float x = static_cast<float>(v[1].asDouble().unwrapOr(NAN));
			float y = static_cast<float>(v[2].asDouble().unwrapOr(NAN));
			float rot = v.size() > 3 ? static_cast<float>(v[3].asDouble().unwrapOr(0)) : 0.f;
			float scale = v.size() > 4 ? static_cast<float>(v[4].asDouble().unwrapOr(1)) : 1.f;
			bool flip = v.size() > 5 ? v[5].asInt().unwrapOr(0) != 0 : false;
			int color = v.size() > 6 ? static_cast<int>(v[6].asInt().unwrapOr(0)) : 0;

			if (!allowed.contains(id) || !std::isfinite(x) || !std::isfinite(y)) { skipped++; continue; }
			if (hasCatalog && !catalog::find(id)) { skipped++; continue; }

			x = std::clamp(x, b.minX - 2.f, b.maxX + 2.f);
			y = std::clamp(y, -3.f, b.maxY + 12.f);
			scale = std::clamp(scale, .25f, 4.f);

			if (nearGameplay(gp, x, y)) { skipped++; continue; }

			// Use the cataloged sprite size to stop decorations piling on top of each other.
			float w = 1.f, h = 1.f;
			if (auto e = catalog::find(id)) {
				w = e->w * scale;
				h = e->h * scale;
			}
			bool crowded = false;
			for (auto const& q : placed) {
				if (std::abs(x - q[0]) < (w + q[2]) * .25f && std::abs(y - q[1]) < (h + q[3]) * .25f) {
					crowded = true;
					break;
				}
			}
			if (crowded) { skipped++; continue; }

			auto obj = editor->createObject(id, ccp(x * 30.f, y * 30.f), false);
			if (!obj) { skipped++; continue; }

			obj->setRotation(rot);
			if (std::abs(scale - 1.f) > .01f) {
				obj->updateCustomScaleX(scale);
				obj->updateCustomScaleY(scale);
			}
			if (flip) obj->setFlipX(true);
			if (color > 0 && obj->m_baseColor) obj->m_baseColor->m_colorID = color;

			created->addObject(obj);
			out.push_back(obj);
			placed.push_back({x, y, w, h});
		}

		// One undo step for the entire decoration pass.
		if (created->count() > 0) {
			editor->addToUndoList(UndoObject::createWithArray(created, UndoCommand::Paste), false);
		}
		return static_cast<int>(created->count());
	}

	std::string shorten(std::string s, size_t n = 180) {
		if (s.size() > n) s = s.substr(0, n) + "...";
		return s;
	}

	std::string trim(std::string s) {
		auto notSpace = [](unsigned char c) { return !std::isspace(c); };
		s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
		s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
		return s;
	}

	void startDecorate(std::shared_ptr<Job> job, int gen, std::string plan) {
		job->onStage(Stage::Decorating, plan);

		auto req = makeRequest(
			job->key,
			Mod::get()->getSettingValue<std::string>("model"),
			decorateSystemPrompt(),
			decorateUserPrompt(*job, plan),
			12000
		);

		g_task.spawn(
			req.post(Mod::get()->getSettingValue<std::string>("api-url")),
			[job, gen](web::WebResponse res) {
				if (gen != g_gen) return;

				if (!res.ok()) {
					std::string hint = res.code() == 401 ? " (check your API key)" : "";
					return job->done(fail(fmt::format("Request failed: HTTP {}{} {}", res.code(), hint,
						shorten(res.string().unwrapOr("")))));
				}

				auto json = res.json();
				if (!json) return job->done(fail("The API returned something that isn't JSON."));
				auto const& v = json.unwrap();
				auto text = extractText(res);

				auto first = text.find('{');
				auto last = text.rfind('}');
				if (first == std::string::npos || last == std::string::npos || last < first) {
					return job->done(fail("The model didn't return usable decoration. Try again."));
				}

				auto parsed = matjson::parse(std::string_view(text).substr(first, last - first + 1));
				if (!parsed) {
					return job->done(fail(
						v["stop_reason"].asString().unwrapOr("") == "max_tokens"
							? "The response was cut off. Try Light density."
							: "The model's response was malformed. Try again."
					));
				}

				// The editor may have been closed while we waited.
				if (GameManager::get()->m_levelEditorLayer != job->editor) {
					return job->done(fail("The editor was closed before decoration finished."));
				}

				job->onStage(Stage::Placing, "");

				Result result;
				int skipped = 0;
				result.placed = applyObjects(job->editor, parsed.unwrap(), job->all, job->b, job->cap, skipped, result.objects);
				if (result.placed == 0) return job->done(fail("Nothing valid came back. Try rewording the prompt."));

				result.ok = true;
				result.message = fmt::format("Placed {} objects ({} skipped).", result.placed, skipped);
				job->done(std::move(result));
			}
		);
	}
}

void run(
	LevelEditorLayer* editor, Request req,
	std::function<void(Stage, std::string)> onStage,
	std::function<void(Result)> done
) {
	auto key = Mod::get()->getSettingValue<std::string>("api-key");
	if (key.empty()) return done(fail("Add your API key in the mod settings first."));
	if (!editor) return done(fail("No editor is open."));

	// Read the level (non-decoration, non-trigger objects only).
	std::vector<GP> all;
	Bounds b{1e9f, -1e9f, 1e9f, -1e9f};
	for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
		if (!obj) continue;
		auto type = obj->m_objectType;
		if (type == GameObjectType::Decoration || type == GameObjectType::Special) continue;
		auto p = obj->getPosition();
		float gx = p.x / 30.f;
		float gy = p.y / 30.f;
		all.push_back({obj->m_objectID, gx, gy});
		b.minX = std::min(b.minX, gx);
		b.maxX = std::max(b.maxX, gx);
		b.minY = std::min(b.minY, gy);
		b.maxY = std::max(b.maxY, gy);
	}
	if (all.empty()) return done(fail("Build some gameplay first, then decorate around it."));
	std::sort(all.begin(), all.end(), [](GP const& a, GP const& c) { return a.x < c.x; });

	float lengthBlocks = std::max(0.f, b.maxX - b.minX);
	std::string analysis = fmt::format(
		"About {} blocks long (~{}s at 1x speed), {} gameplay objects, height {} to {} blocks. {}",
		static_cast<int>(lengthBlocks), static_cast<int>(lengthBlocks / 10.39f), all.size(),
		roundHalf(b.minY), roundHalf(b.maxY),
		catalog::isComplete() ? "Sprite catalog ready." : "No sprite catalog yet, so picks will be less precise."
	);

	auto job = std::make_shared<Job>(Job{
		editor, std::move(req), std::move(all), b, 0, analysis, key, std::move(onStage), std::move(done)
	});
	job->cap = maxObjects(job->req.density);

	g_gen++;
	int gen = g_gen;

	job->onStage(Stage::Reading, analysis);
	job->onStage(Stage::Planning, "");

	// Quick, cheap planning pass. If it fails we just carry on without a plan.
	auto planReq = makeRequest(
		key, Mod::get()->getSettingValue<std::string>("catalog-model"),
		planSystemPrompt(), planUserPrompt(*job), 300
	);
	g_planTask.spawn(
		planReq.post(Mod::get()->getSettingValue<std::string>("api-url")),
		[job, gen](web::WebResponse res) {
			if (gen != g_gen) return;
			std::string plan;
			if (res.ok()) plan = shorten(trim(extractText(res)), 600);
			startDecorate(job, gen, plan);
		}
	);
}

void cancel() {
	g_gen++;
	g_planTask.cancel();
	g_task.cancel();
}

void removeObjects(LevelEditorLayer* editor, Result const& result, size_t undoBefore) {
	if (!editor) return;
	for (auto const& obj : result.objects) {
		editor->removeObject(obj, true);
	}
	auto undo = editor->m_undoObjects;
	if (undo && undo->count() == undoBefore + 1) undo->removeLastObject();
}

}
