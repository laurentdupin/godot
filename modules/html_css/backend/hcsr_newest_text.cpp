#include "hcsr_newest_text.h"

#include "../bridge/html_asset_provider.h"

#include "core/io/file_access.h"
#include "core/os/mutex.h"
#include "core/string/regex.h"
#include "servers/text/text_server.h"

#include <cstdlib>

namespace {
struct SharedFont {
	Ref<Font> font;
	int users = 0;
};
Mutex shared_font_mutex;
HashMap<String, SharedFont> shared_fonts;

template <class Factory>
Ref<Font> acquire_shared_font(const String &key, HashSet<String> &owned, Factory create) {
	MutexLock lock(shared_font_mutex);
	if (SharedFont *entry = shared_fonts.getptr(key)) {
		if (!owned.has(key)) {
			++entry->users;
			owned.insert(key);
		}
		return entry->font;
	}
	Ref<Font> font = create();
	if (font.is_valid()) {
		shared_fonts.insert(key, { font, 1 });
		owned.insert(key);
	}
	return font;
}
} //namespace

static String decode(hcsr_utf8_t value) {
	return String::utf8(value.data, value.length);
}

// CSS Fonts weight matching is directional, with a special 400..500 search.
static int weight_rank(int requested, int minimum, int maximum) {
	if (requested >= minimum && requested <= maximum) {
		return 0;
	}
	if (requested < 400) {
		return maximum < requested ? requested - maximum : 1000 + minimum - requested;
	}
	if (requested > 500) {
		return minimum > requested ? minimum - requested : 1000 + requested - maximum;
	}
	if (minimum > requested && minimum <= 500) {
		return minimum - requested;
	}
	return maximum < requested ? 1000 + requested - maximum : 2000 + minimum - 500;
}

void HCSRNewestText::configure(const Ref<HTMLDocument> &p_document, const String &css) {
	document = p_document;
	configuration++;
	authors.clear();
	add_stylesheet(css, p_document->get_html_file().get_base_dir());
}

void HCSRNewestText::add_stylesheet(const String &css, const String &base) {
	RegEx faces("(?is)@font-face\\s*\\{([^}]+)\\}");
	RegEx family("(?i)font-family\\s*:\\s*([^;]+)");
	RegEx source("(?i)url\\(\\s*['\"]?([^)'\"]+)");
	RegEx weight("(?i)font-weight\\s*:\\s*([^;}]+)");
	for (const Ref<RegExMatch> &match : faces.search_all(css)) {
		String body = match->get_string(1);
		Ref<RegExMatch> f = family.search(body), s = source.search(body), w = weight.search(body);
		if (f.is_valid() && s.is_valid()) {
			String value = w.is_valid() ? w->get_string(1).strip_edges().to_lower() : "normal";
			PackedStringArray bounds = value.replace("\t", " ").split(" ", false);
			int minimum = 400, maximum = 400;
			if (value == "bold") {
				minimum = maximum = 700;
			} else if (value != "normal") {
				if (bounds.is_empty() || bounds.size() > 2 || !bounds[0].is_valid_int() || (bounds.size() == 2 && !bounds[1].is_valid_int())) {
					continue;
				}
				minimum = bounds[0].to_int();
				maximum = bounds.size() == 2 ? int(bounds[1].to_int()) : minimum;
				if (minimum < 1 || maximum > 1000 || minimum > maximum) {
					continue;
				}
			}
			authors.push_back({ f->get_string(1).strip_edges().unquote().to_lower(), (s->get_string(1).contains("://") || s->get_string(1).is_absolute_path() || base.is_empty()) ? s->get_string(1).strip_edges() : base.path_join(s->get_string(1).strip_edges()).simplify_path(),
					minimum, maximum, body.to_lower().contains("italic") });
		}
	}
}

Ref<Font> HCSRNewestText::resolve(const hcsr_shape_request_t &request) {
	const String family = decode(request.family);
	const int weight = request.weight;
	const bool italic = request.italic != 0;
	Dictionary requested_axes;
	requested_axes[int64_t(0x77647468)] = request.width_percent;
	requested_axes[int64_t(0x6974616c)] = italic ? 1.0f : 0.0f;
	requested_axes[int64_t(0x736c6e74)] = -request.slant_degrees;
	if (request.optical_sizing) {
		requested_axes[int64_t(0x6f70737a)] = request.size;
	}
	for (size_t i = 0; i < request.variation_count; ++i) {
		requested_axes[int64_t(request.variations[i].tag)] = request.variations[i].value;
	}
	String key = uitos(configuration) + "|" + family + "|" + itos(weight) + "|" + itos(italic);
	key += "|" + rtos(request.width_percent) + "|" + rtos(request.slant_degrees);
	bool explicit_optical_size = false;
	for (size_t i = 0; i < request.variation_count; ++i) {
		key += "|" + uitos(request.variations[i].tag) + ":" + rtos(request.variations[i].value);
		explicit_optical_size |= request.variations[i].tag == 0x6f70737a;
	}
	for (const AuthorFace &face : authors) {
		key += "|" + face.family + ":" + face.source + ":" + itos(face.weight) + ":" + itos(face.maximum_weight) + ":" + itos(face.italic);
	}
	const String configuration_key = key;
	if (const bool *supports_optical = optical_sizing_support.getptr(configuration_key)) {
		key += "|" + (request.optical_sizing && !explicit_optical_size && *supports_optical ? rtos(request.size) : String("none"));
		if (const Ref<Font> *cached = fonts.getptr(key)) {
			return *cached;
		}
	}
	PackedStringArray names;
	Vector<const AuthorFace *> selected_faces;
	for (const String &part : family.split(",")) {
		const AuthorFace *selected = nullptr;
		String name = part.strip_edges().unquote();
		String generic = name.to_lower();
#ifdef WINDOWS_ENABLED
		if (generic == "system-ui") {
			names.push_back("Segoe UI");
		} else
#endif
			names.push_back(generic == "sans-serif" || generic == "system-ui" ? "Arial" : generic == "serif" ? "Times New Roman"
							: generic == "monospace"														 ? "Consolas"
																											 : name);
		for (const AuthorFace &face : authors) {
			if (face.family == name.to_lower() && (!selected || weight_rank(weight, face.weight, face.maximum_weight) + (face.italic != italic ? 10000 : 0) <= weight_rank(weight, selected->weight, selected->maximum_weight) + (selected->italic != italic ? 10000 : 0))) {
				selected = &face;
			}
		}
		if (selected) {
			selected_faces.push_back(selected);
		}
	}
	Ref<SystemFont> fallback;
	const String system_key = family + "|" + itos(weight) + "|" + itos(italic);
	if (const Ref<SystemFont> *cached = system_fonts.getptr(system_key)) {
		fallback = *cached;
	} else {
		fallback = acquire_shared_font("system|" + system_key, shared_font_keys, [&]() -> Ref<Font> {
			Ref<SystemFont> fallback;
			fallback.instantiate();
			fallback->set_font_names(names);
			fallback->set_font_weight(weight);
			fallback->set_font_italic(italic);
			fallback->set_hinting(TextServer::HINTING_NONE);
			fallback->set_subpixel_positioning(TextServer::SUBPIXEL_POSITIONING_DISABLED);
			fallback->set_oversampling(1);
			return fallback;
		});
		system_fonts.insert(system_key, fallback);
	}
	TypedArray<Font> resolved;
	for (const AuthorFace *selected : selected_faces) {
		const String face_key = uitos(configuration) + "|" + selected->source;
		Ref<FontFile> file;
		if (const Ref<FontFile> *cached = face_files.getptr(face_key)) {
			file = *cached;
		} else {
			String resolved_source;
			if (HTMLGodotAssetProvider::resolve_asset_path(document, selected->source, resolved_source) != OK) {
				continue;
			}
			const String shared_key = "asset|" + document->get_package_file() + "|" + resolved_source + "|" + uitos(FileAccess::get_modified_time(resolved_source));
			file = acquire_shared_font(shared_key, shared_font_keys, [&]() -> Ref<Font> {
				HTMLAssetResource asset;
				if (HTMLGodotAssetProvider::load_asset(document, selected->source, asset) != OK) {
					return Ref<Font>();
				}
				Ref<FontFile> file;
				file.instantiate();
				file->set_data(asset.bytes);
				file->set_hinting(TextServer::HINTING_NONE);
				file->set_subpixel_positioning(TextServer::SUBPIXEL_POSITIONING_DISABLED);
				file->set_oversampling(1);
				return file;
			});
			if (file.is_null()) {
				continue;
			}
			face_files.insert(face_key, file);
		}
		Ref<FontVariation> variation;
		variation.instantiate();
		variation->set_base_font(file);
		Dictionary axes;
		TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
		axes[ts->name_to_tag("weight")] = CLAMP(weight, selected->weight, selected->maximum_weight);
		const bool variable_italic = file->get_supported_variation_list().has(ts->name_to_tag("italic"));
		if (variable_italic) {
			axes[ts->name_to_tag("italic")] = italic ? 1 : 0;
		}
		const Array axis_keys = requested_axes.keys();
		for (int i = 0; i < axis_keys.size(); ++i) {
			axes[axis_keys[i]] = requested_axes[axis_keys[i]];
		}
		variation->set_variation_opentype(axes);
		// Keep shaping and rasterization on the same synthesized FontVariation RID.
		// Real bold faces and ranges containing bold must never be emboldened twice.
		if (weight >= 600 && selected->maximum_weight < 600) {
			variation->set_variation_embolden(0.5f);
		}
		cache_font_metrics(variation, weight);
		const TypedArray<RID> rids = variation->get_rids();
		if (!rids.is_empty()) {
			FontMetrics *metadata = font_metrics.getptr(rids[0]);
			metadata->authored = true;
			metadata->italic_face = metadata->italic_face || selected->italic || (variable_italic && italic);
		}
		resolved.push_back(variation);
	}
	Ref<FontVariation> fallback_variation;
	fallback_variation.instantiate();
	fallback_variation->set_base_font(fallback);
	fallback_variation->set_variation_opentype(requested_axes);
	resolved.push_back(fallback_variation);
	Ref<Font> font = resolved[0];
	if (resolved.size() > 1) {
		TypedArray<Font> fallbacks;
		for (int i = 1; i < resolved.size(); i++) {
			fallbacks.push_back(resolved[i]);
		}
		font->set_fallbacks(fallbacks);
	}
	for (const Ref<Font> &resolved_font : resolved) {
		cache_font_metrics(resolved_font, weight);
	}
	// Static faces do not acquire a new appearance when CSS font-size changes.
	// Keep size in the identity only if a face in the actual fallback chain has
	// an optical-size axis. Explicit opsz values already belong to the key.
	bool supports_optical = false;
	TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
	for (const Ref<Font> &resolved_font : resolved) {
		for (const RID &rid : resolved_font->get_rids()) {
			supports_optical |= ts->font_supported_variation_list(rid).has(int64_t(0x6f70737a));
		}
	}
	optical_sizing_support.insert(configuration_key, supports_optical);
	key = configuration_key + "|" + (request.optical_sizing && !explicit_optical_size && supports_optical ? rtos(request.size) : String("none"));
	fonts.insert(key, font);
	return font;
}

int32_t HCSR_CALL HCSRNewestText::callback(void *user, const hcsr_shape_request_t *request, hcsr_shape_result_t *result) {
	return static_cast<HCSRNewestText *>(user)->shape(*request, *result);
}

void HCSRNewestText::cache_font_metrics(const Ref<Font> &font, int weight) {
	const TypedArray<RID> rids = font->get_rids();
	if (rids.is_empty()) {
		return;
	}
	const RID rid = rids[0];
	if (font_metrics.has(rid)) {
		return;
	}
	// Keep Godot's glyph IDs/shaping and atlas. Only the unrounded CSS metrics
	// come from the same codec used by the interactive host, once per font RID.
	Ref<Font> base = font;
	while (base.is_valid()) {
		Ref<FontVariation> variation = base;
		Ref<SystemFont> system = base;
		if (variation.is_valid()) {
			base = variation->_get_base_font_or_default();
		} else if (system.is_valid()) {
			base = system->_get_base_font_or_default();
		} else {
			break;
		}
	}
	FontMetrics metrics = {};
	TextServer *text_server = TextServerManager::get_singleton()->get_primary_interface().ptr();
	metrics.italic_face = text_server->font_get_style(rid).has_flag(TextServer::FONT_ITALIC) || text_server->font_get_transform(rid) != Transform2D();
	Ref<FontFile> file = base;
	if (file.is_valid()) {
		metrics.source = file;
		metrics.face_index = text_server->font_get_face_index(rid);
		metrics.coordinates = text_server->font_get_variation_coordinates(rid);
		metrics.weight = weight;
		const PackedByteArray data = file->get_data();
		hcsr_font_face_id face = 0;
		TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
		if (hcsr_font_register(data.ptr(), data.size(), ts->font_get_face_index(rid), &face)) {
			const Dictionary coordinates = ts->font_get_variation_coordinates(rid);
			const Array keys = coordinates.keys();
			Vector<hcsr_font_variation> axes;
			for (int i = 0; i < keys.size(); ++i) {
				const uint32_t tag = keys[i].get_type() == Variant::INT ? uint32_t(int64_t(keys[i])) : uint32_t(ts->name_to_tag(String(keys[i])));
				axes.push_back({ tag, float(coordinates[keys[i]]) });
			}
			hcsr_font_face_id instance = 0;
			if (hcsr_font_create_variation_instance(face, axes.ptr(), axes.size(), &instance)) {
				hcsr_font_get_metrics_variation(instance, 1024, weight, &metrics);
				hcsr_font_get_decoration_metrics(instance, 1024, weight, &metrics.decoration);
				metrics.italic_face = metrics.italic_face || hcsr_font_has_axis(instance, 0x6974616c) || hcsr_font_has_axis(instance, 0x736c6e74);
				hcsr_font_unregister(instance);
			}
			metrics.has_vertical_metrics = hcsr_font_has_vertical_metrics(face) != 0;
			hcsr_font_unregister(face);
			metrics.ascent /= 1024;
			metrics.descent /= 1024;
			metrics.line_gap /= 1024;
			metrics.x_height /= 1024;
			metrics.maximum_width /= 1024;
			metrics.decoration.underline_offset /= 1024;
			metrics.decoration.underline_thickness /= 1024;
			metrics.decoration.normalized_ascent /= 1024;
			metrics.decoration.normalized_descent /= 1024;
		}
	}
	font_metrics.insert(rid, metrics);
	for (const Ref<Font> &fallback : font->get_fallbacks()) {
		cache_font_metrics(fallback, weight);
	}
}

int HCSRNewestText::shape(const hcsr_shape_request_t &request, hcsr_shape_result_t &result) {
	TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
	if (request.variation_count > 65535 || (request.variation_count && !request.variations)) {
		return 0;
	}
	Ref<Font> font = resolve(request);
	const String text = decode(request.text);
	const float scale = request.size / 64.0f;
	float glyph_scale = scale;
	float reference_aspect = request.size_adjust_aspect;
	RID shaped = ts->create_shaped_text(request.rtl ? TextServer::DIRECTION_RTL : TextServer::DIRECTION_LTR,
			request.vertical ? TextServer::ORIENTATION_VERTICAL : TextServer::ORIENTATION_HORIZONTAL);
	Dictionary features;
	for (size_t i = 0; i < request.feature_count; i++) {
		features[int64_t(request.features[i].tag)] = request.features[i].value;
	}
	const char *language_override = request.language_override ? hcsr_font_language_for_tag(request.language_override) : nullptr;
	bool ok = ts->shaped_text_add_string(shaped, text, font->get_rids(), 64, features, language_override ? String::utf8(language_override) : decode(request.language)) && ts->shaped_text_shape(shaped);
	if (!ok) {
		ts->free_rid(shaped);
		return 0;
	}
	cache_font_metrics(font, request.weight);
	float ascent = 0, descent = 0, gap = 0, x_height = request.size * .5f;
	RID previous_metrics_rid;
	hcsr_shape_run_t run_metrics = {};
	float synthesized_vertical_advance = 0;
	Vector<int> utf16;
	utf16.resize(text.length() + 1);
	int offset = 0;
	for (int i = 0; i < text.length(); i++) {
		utf16.write[i] = offset;
		offset += text[i] > 0xffff ? 2 : 1;
	}
	utf16.write[text.length()] = offset;
	scratch.clear();
	scratch_runs.clear();
	const Glyph *glyphs = ts->shaped_text_get_glyphs(shaped);
	for (int i = 0; i < ts->shaped_text_get_glyph_count(shaped); i++) {
		const Glyph &g = glyphs[i];
		if (!g.font_rid.is_valid()) {
			continue;
		}
		if (g.font_rid != previous_metrics_rid) {
			if (run_metrics.glyph_count > 0) {
				scratch_runs.push_back(run_metrics);
			}
			run_metrics = {};
			run_metrics.glyph_start = scratch.size();
			synthesized_vertical_advance = 0;
			const FontMetrics *metrics = font_metrics.getptr(g.font_rid);
			float aspect = .5f;
			if (request.size_adjust_metric == 0 && metrics && metrics->x_height > 0) {
				aspect = metrics->x_height;
			} else if (request.size_adjust_metric != 0) {
				const char32_t character = request.size_adjust_metric == 1 ? U'H' : request.size_adjust_metric == 2 ? U'0'
																													: U'\u6c34';
				const int64_t glyph = ts->font_get_glyph_index(g.font_rid, 64, character, 0);
				if (glyph) {
					aspect = (request.size_adjust_metric == 1 || request.size_adjust_metric == 4)
							? ts->font_get_glyph_size(g.font_rid, Vector2i(64, 0), glyph).y / 64.0f
							: ts->font_get_glyph_advance(g.font_rid, 64, glyph).x / 64.0f;
				} else {
					aspect = request.size_adjust_metric == 1 ? .7f : 1;
				}
			}
			if (request.size_adjust_from_font && !previous_metrics_rid.is_valid()) {
				reference_aspect = aspect;
			}
			const float actual_size = request.size_adjust_enabled
					? CLAMP(request.size * reference_aspect / MAX(.0001f, aspect), 0.0f, 65536.0f)
					: request.size;
			glyph_scale = actual_size / 64.0f;
			run_metrics.raster_font_size = actual_size;
			if (metrics) {
				run_metrics.normalized_ascent = metrics->decoration.normalized_ascent * actual_size;
				run_metrics.normalized_descent = metrics->decoration.normalized_descent * actual_size;
			}
			if (metrics) {
				run_metrics.underline_offset = metrics->decoration.underline_offset * actual_size;
				run_metrics.underline_thickness = metrics->decoration.underline_thickness * actual_size;
			}
			if (metrics && metrics->ascent + metrics->descent > 0) {
				run_metrics.ascent = metrics->ascent * actual_size;
				if (request.allow_style_synthesis && !metrics->italic_face &&
						(metrics->authored ? request.slant_degrees >= 14 : request.slant_degrees == 14)) {
					run_metrics.synthetic_skew = 0.25f;
				}
				if (request.vertical && !metrics->has_vertical_metrics) {
					synthesized_vertical_advance = Math::round(metrics->ascent * actual_size) + Math::round(metrics->descent * actual_size);
				}
				run_metrics.descent = metrics->descent * actual_size;
				run_metrics.line_gap = metrics->line_gap * actual_size;
				run_metrics.x_height = metrics->x_height * actual_size;
				run_metrics.maximum_width = metrics->maximum_width * actual_size;
				ascent = MAX(ascent, metrics->ascent * actual_size);
				descent = MAX(descent, metrics->descent * actual_size);
				gap = MAX(gap, metrics->line_gap * actual_size);
				if (!previous_metrics_rid.is_valid() && metrics->x_height > 0) {
					x_height = metrics->x_height * actual_size;
				}
			} else {
				// Godot can select an implicit system fallback whose bytes are not
				// exposed by Font. Preserve its metrics rather than using another face.
				run_metrics.ascent = (float)ts->font_get_ascent(g.font_rid, 64) * glyph_scale;
				run_metrics.descent = (float)ts->font_get_descent(g.font_rid, 64) * glyph_scale;
				ascent = MAX(ascent, (float)ts->font_get_ascent(g.font_rid, 64) * glyph_scale);
				descent = MAX(descent, (float)ts->font_get_descent(g.font_rid, 64) * glyph_scale);
			}
			previous_metrics_rid = g.font_rid;
		}
		Vector2 origin = ts->font_get_glyph_offset(g.font_rid, Vector2i(64, 0), g.index) * glyph_scale;
		Vector2 size = ts->font_get_glyph_size(g.font_rid, Vector2i(64, 0), g.index) * glyph_scale;
		for (int repeat = 0; repeat < g.repeat; repeat++) {
			run_metrics.glyph_count++;
			scratch.push_back({ g.font_rid.get_id(), (uint32_t)g.index, (uint32_t)utf16[CLAMP(g.start, 0, text.length())],
					g.x_off * glyph_scale, g.y_off * glyph_scale, request.vertical ? 0 : g.advance * glyph_scale,
					request.vertical ? (synthesized_vertical_advance > 0 && g.advance != 0 ? synthesized_vertical_advance : g.advance * glyph_scale) : 0, origin.x, origin.y, size.x, size.y });
		}
	}
	if (run_metrics.glyph_count > 0) {
		scratch_runs.push_back(run_metrics);
	}
	result = { scratch.ptr(), (size_t)scratch.size(), ascent, descent, gap, x_height, scratch_runs.ptr(), (size_t)scratch_runs.size() };
	ts->free_rid(shaped);
	return 1;
}

HCSRNewestText::~HCSRNewestText() {
	hcsr_font_free_glyph_outline(&scratch_outline);
	for (const KeyValue<RID, FontMetrics> &entry : font_metrics) {
		if (entry.value.caret_face) {
			hcsr_font_unregister(entry.value.caret_face);
		}
	}
	MutexLock lock(shared_font_mutex);
	for (const String &key : shared_font_keys) {
		SharedFont *entry = shared_fonts.getptr(key);
		if (entry && --entry->users == 0) {
			shared_fonts.erase(key);
		}
	}
}

Dictionary HCSRNewestText::get_statistics() const {
	MutexLock lock(shared_font_mutex);
	Dictionary result;
	result["view_font_stacks"] = fonts.size();
	result["view_shared_font_references"] = shared_font_keys.size();
	result["process_shared_font_resources"] = shared_fonts.size();
	uint64_t view_bytes = 0, process_bytes = 0;
	HashSet<ObjectID> measured, view_measured;
	for (const auto &item : shared_fonts) {
		Ref<Font> base = item.value.font;
		if (Ref<SystemFont>(base).is_valid()) {
			base = Ref<SystemFont>(base)->_get_base_font_or_default();
		}
		Ref<FontFile> file = base;
		if (file.is_valid()) {
			const ObjectID identity = file->get_instance_id();
			const uint64_t bytes = file->get_data().size();
			if (!measured.has(identity)) {
				measured.insert(identity);
				process_bytes += bytes;
			}
			if (shared_font_keys.has(item.key) && !view_measured.has(identity)) {
				view_measured.insert(identity);
				view_bytes += bytes;
			}
		}
	}
	result["process_shared_base_font_bytes"] = process_bytes;
	result["view_shared_base_font_bytes"] = view_bytes;
	return result;
}
// The font engine's own face for a font of the text server, for what the text server does not expose.
HCSRNewestText::FontMetrics *HCSRNewestText::engine_face(uint64_t p_face) {
	FontMetrics *metrics = font_metrics.getptr(RID::from_uint64(p_face));
	if (!metrics || metrics->source.is_null()) {
		return nullptr;
	}
	if (!metrics->caret_face) {
		const PackedByteArray bytes = metrics->source->get_data();
		hcsr_font_face_id base = 0;
		if (!hcsr_font_register(bytes.ptr(), bytes.size(), metrics->face_index, &base)) {
			return nullptr;
		}
		Vector<hcsr_font_variation> axes;
		const Array keys = metrics->coordinates.keys();
		TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
		for (int i = 0; i < keys.size(); i++) {
			const uint32_t tag = keys[i].get_type() == Variant::INT ? uint32_t(int64_t(keys[i])) : uint32_t(ts->name_to_tag(String(keys[i])));
			axes.push_back({ tag, float(metrics->coordinates[keys[i]]) });
		}
		hcsr_font_create_variation_instance(base, axes.ptr(), axes.size(), &metrics->caret_face);
		hcsr_font_unregister(base);
	}
	return metrics->caret_face ? metrics : nullptr;
}

int32_t HCSR_CALL HCSRNewestText::outline_callback(void *user, uint64_t face, uint32_t glyph, float size, hcsr_outline_result_t *result) {
	if (!user || !result) {
		return 0;
	}
	*result = {};
	HCSRNewestText *owner = static_cast<HCSRNewestText *>(user);
	const FontMetrics *metrics = owner->engine_face(face);
	hcsr_font_free_glyph_outline(&owner->scratch_outline);
	if (!metrics || !hcsr_font_get_glyph_outline(metrics->caret_face, glyph, size, metrics->weight, &owner->scratch_outline)) {
		return 0;
	}
	*result = { owner->scratch_outline.points, owner->scratch_outline.contour_ends, owner->scratch_outline.contour_count };
	return 1;
}

int32_t HCSR_CALL HCSRNewestText::caret_callback(void *user, uint64_t face, uint32_t glyph, float size, uint32_t direction, hcsr_caret_result_t *result) {
	if (!user || !result || direction > 2) {
		return 0;
	}
	*result = {};
	HCSRNewestText *owner = static_cast<HCSRNewestText *>(user);
	const FontMetrics *metrics = owner->engine_face(face);
	if (!metrics) {
		return 0;
	}
	int32_t count = 0;
	if (!hcsr_font_get_ligature_carets(metrics->caret_face, glyph, size, metrics->weight, hcsr_text_direction(direction), nullptr, 0, &count) || count <= 0 || count > 65535) {
		return 0;
	}
	owner->scratch_carets.resize(count);
	if (!hcsr_font_get_ligature_carets(metrics->caret_face, glyph, size, metrics->weight, hcsr_text_direction(direction), owner->scratch_carets.ptrw(), count, &count)) {
		return 0;
	}
	result->positions = owner->scratch_carets.ptr();
	result->count = count;
	return 1;
}
