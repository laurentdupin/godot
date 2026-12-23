#include "hcsr_newest_raster_resources.h"
#include "hcsr_image_codec.h"
#include "../bridge/html_asset_provider.h"
#include "core/crypto/crypto_core.h"
#include "core/io/xml_parser.h"
#include "servers/text/text_server.h"
#include <cmath>



Vector<uint8_t> HCSRNewestRasterResources::page_pixels(int page,const Rect2i &region) const {
    Vector<uint8_t> pixels;
    ERR_FAIL_COND_V(pixels.resize(region.size.x*region.size.y*4)!=OK,pixels);
    if(page==0) { memset(pixels.ptrw(),0,pixels.size());return pixels; }
    const hcsr_atlas_region_t r{region.position.x,region.position.y,region.size.x,region.size.y};
    ERR_FAIL_COND_V(hcsr_atlas_copy_region(atlas,page-1,&r,reinterpret_cast<uint32_t *>(pixels.ptrw()),pixels.size()/4)!=HCSR_OK,Vector<uint8_t>());
    return pixels;
}
Vector<Rect2i> HCSRNewestRasterResources::page_updates(int page) const {
    Vector<Rect2i> result;
    if(page==0) return result;
    const int count=hcsr_atlas_update_count(atlas,page-1);
    for(int i=0;i<count;++i) { hcsr_atlas_region_t r{};
        if(hcsr_atlas_get_update(atlas,page-1,i,&r)==HCSR_OK) result.push_back(Rect2i(r.x,r.y,r.width,r.height));
    }
    return result;
}

static String raster_suffix(const Size2i &raster, float stroke_scale) {
    return raster.x <= 0 ? String() : "\nraster:" + itos(raster.x) + ":" + itos(raster.y) + (stroke_scale != 1 ? ":" + rtos(stroke_scale) : String());
}

// Caller holds image_mutex. Metadata stays, so another size decodes only its own raster.
void HCSRNewestRasterResources::release_decoded(const String &source_key, const Size2i &raster, float stroke_scale) {
    decoded_sources.erase(source_key);
    if (raster.x > 0) decoded_sources.erase(source_key + raster_suffix(raster, stroke_scale));
}

static bool svg_has_filters(const Vector<uint8_t> &bytes) {
    XMLParser parser;
    if (parser.open_buffer(bytes) != OK) return false;
    while (parser.read() == OK) {
        if (parser.get_node_type() == XMLParser::NODE_ELEMENT && parser.get_node_name().get_slice(":", parser.get_node_name().contains(":") ? 1 : 0) == "filter") return true;
    }
    return false;
}

static bool read_image_bytes(const Ref<HTMLDocument> &document,const String &source,Vector<uint8_t> &bytes,String &mime) {
	if (source.begins_with("data:")) {
		const int comma = source.find(",");
		if (comma >= 0) {
			mime = source.substr(5, comma - 5).to_lower();
			const String data = source.substr(comma + 1);
			if (mime.ends_with(";base64")) {
				const CharString encoded = data.ascii();
				bytes.resize(encoded.length());
				size_t length = 0;
				if (CryptoCore::b64_decode(bytes.ptrw(), bytes.size(), &length,
							(const uint8_t *)encoded.get_data(), encoded.length()) == OK) {
					bytes.resize(length);
				} else {
					bytes.clear();
				}
			} else {
				const CharString decoded = data.uri_decode().utf8();
				bytes.resize(decoded.length());
				if (!bytes.is_empty()) {
					memcpy(bytes.ptrw(), decoded.get_data(), bytes.size());
				}
			}
		}
	} else {
		HTMLAssetResource asset;
		if (HTMLGodotAssetProvider::load_asset(document, source, asset) == OK) {
			bytes = asset.bytes;
			mime = asset.mime_type;
		}
	}
    return !bytes.is_empty();
}

Ref<Image> HCSRNewestRasterResources::load_image(const Ref<HTMLDocument> &document, const String &source, int width, int height, float content_width, float content_height, float stroke_scale) {
    // Caller holds image_mutex. Metadata does not allocate atlas/GPU resources.
    const String key = (document.is_valid() ? document->get_html_file() + "|" + document->get_resource_root() : String()) + "\n" + source + raster_suffix(Size2i(width, height), stroke_scale);
    const bool tile = content_width > 0 && content_height > 0;
    if (!tile) if (const Ref<Image> *cached = decoded_sources.getptr(key)) return *cached;
    Vector<uint8_t> bytes;String mime;
    read_image_bytes(document,source,bytes,mime);
	Ref<Image> image;
	image.instantiate();
	Error error = ERR_FILE_UNRECOGNIZED;
    bool non_scaling_stroke = false;
	if (!bytes.is_empty()) {
		if (mime.begins_with("image/svg+xml")) {
			// Share LunaSVG with Interactive where supported. LunaSVG skips
            // SVG filters, so filtered assets use Godot's opacity-corrected ThorVG.
            if (svg_has_filters(bytes)) {
                if (tile) return Ref<Image>();
                error = image->load_svg_from_buffer(bytes, width > 0 ? float(width) / MAX(1, source_metadata[(document.is_valid() ? document->get_html_file() + "|" + document->get_resource_root() : String()) + "\n" + source].size.x) : 1.0f);
            } else {
            non_scaling_stroke = hcsr_svg_has_non_scaling_stroke(bytes.ptr(), bytes.size());
            hcsr_decoded_image decoded = {};
            if (tile ? hcsr_svg_decode_stroked_tile_bgra32(bytes.ptr(), bytes.size(), width, height, content_width, content_height, stroke_scale, &decoded)
                     : hcsr_svg_decode_stroked_bgra32(bytes.ptr(), bytes.size(), width, height, stroke_scale, &decoded)) {
                Vector<uint8_t> rgba;
                rgba.resize(decoded.width * decoded.height * 4);
                for (int y = 0; y < decoded.height; ++y) {
                    const uint8_t *src = decoded.pixels + y * decoded.stride;
                    uint8_t *dst = rgba.ptrw() + y * decoded.width * 4;
                    for (int x = 0; x < decoded.width; ++x) {
                        dst[x*4] = src[x*4+2]; dst[x*4+1] = src[x*4+1];
                        dst[x*4+2] = src[x*4]; dst[x*4+3] = src[x*4+3];
                    }
                }
                image->set_data(decoded.width, decoded.height, false, Image::FORMAT_RGBA8, rgba);
                hcsr_image_free(&decoded);
                error = OK;
            }
            }
		} else if (tile) {
            return Ref<Image>();
        } else if (mime.begins_with("image/png") || mime.begins_with("image/jpeg") || mime.begins_with("image/bmp")) {
            // Both hosts read identical raw, straight-alpha codec pixels. CSS
            // orientation is applied by the shared scene appearance consumer.
            hcsr_decoded_image decoded{};
            if(hcsr_image_decode_bgra32(bytes.ptr(),bytes.size(),&decoded)) {
                Vector<uint8_t> rgba;rgba.resize(decoded.width*decoded.height*4);
                for(int y=0;y<decoded.height;y++)for(int x=0;x<decoded.width;x++) {
                    const uint8_t *src=decoded.pixels+y*decoded.stride+x*4;
                    uint8_t *dst=rgba.ptrw()+(y*decoded.width+x)*4;
                    dst[0]=src[2];dst[1]=src[1];dst[2]=src[0];dst[3]=src[3];
                }
                image->set_data(decoded.width,decoded.height,false,Image::FORMAT_RGBA8,rgba);
                hcsr_image_free(&decoded);error=OK;
            }
		} else if (mime.begins_with("image/webp")) {
			error = image->load_webp_from_buffer(bytes);

		}
	}
    if (error != OK || image->is_empty()) image.unref();
    else decoded_images++;
    if (!tile) decoded_sources.insert(key, image);
    if (width == 0) source_metadata.insert(key,SourceMetadata{image.is_valid()?image->get_size():Size2i(),
        bytes.is_empty()?1:hcsr_image_get_orientation(bytes.ptr(),bytes.size()),non_scaling_stroke});
    return image;
}

bool HCSRNewestRasterResources::copy_mask_pixels(const Ref<HTMLDocument> &document,const String &source,
        int width,int height,float reference_width,float reference_height,uint32_t mode,Vector<uint8_t> &pixels,hcsr_image_pixels_t &output) {
    MutexLock lock(image_mutex);
    int separator=source.rfind("#");
    if(separator<0 || width<=0 || height<=0 || width>2048 || height>2048)return false;
    Vector<uint8_t> bytes;String mime;
    if(!read_image_bytes(document,source.substr(0,separator),bytes,mime) || !mime.begins_with("image/svg+xml"))return false;
    const CharString fragment=source.substr(separator+1).uri_decode().utf8();
    hcsr_decoded_image decoded{};
    if(!hcsr_svg_decode_mask_bgra32(bytes.ptr(),bytes.size(),fragment.get_data(),fragment.length(),
        width,height,reference_width,reference_height,mode,&decoded))return false;
    if(pixels.resize(decoded.stride*decoded.height)!=OK){hcsr_image_free(&decoded);return false;}
    memcpy(pixels.ptrw(),decoded.pixels,pixels.size());
    output.width=decoded.width;output.height=decoded.height;output.stride=decoded.stride;
    output.pixels=pixels.ptr();output.length=pixels.size();hcsr_image_free(&decoded);return true;
}

bool HCSRNewestRasterResources::copy_tile_pixels(const Ref<HTMLDocument> &document,const String &source,
        int width,int height,float content_width,float content_height,Vector<uint8_t> &pixels,hcsr_image_pixels_t &output) {
    MutexLock lock(image_mutex);
    if (width <= 0 || height <= 0 || width > 2048 || height > 2048) return false;
    Ref<Image> image=load_image(document,source,width,height,content_width,content_height,output.stroke_scale);
    if (image.is_null()) return false;
    const Vector<uint8_t> rgba=image->get_data();
    pixels.resize(rgba.size());
    for (int i=0;i<width*height;i++) {
        pixels.ptrw()[i*4]=rgba[i*4+2];pixels.ptrw()[i*4+1]=rgba[i*4+1];
        pixels.ptrw()[i*4+2]=rgba[i*4];pixels.ptrw()[i*4+3]=rgba[i*4+3];
    }
    output.width=width;output.height=height;output.stride=width*4;
    output.pixels=pixels.ptr();output.length=pixels.size();
    return true;
}

bool HCSRNewestRasterResources::copy_source_pixels(const Ref<HTMLDocument> &document, const String &source,
        int width, int height, Vector<uint8_t> &pixels, hcsr_image_pixels_t &output) {
    MutexLock lock(image_mutex);
    // Generated appearances have an explicit requested raster size. Do not
    // substitute the ordinary image atlas's power-of-two upgrade buckets.

    const String source_key = (document.is_valid() ? document->get_html_file() + "|" + document->get_resource_root() : String()) + "\n" + source;
    Ref<Image> image;
    Size2i natural;
    if (!source_metadata.has(source_key)) {
        image=load_image(document,source);
        if(image.is_null())return false;
    }
    const SourceMetadata metadata=source_metadata[source_key];
    natural=metadata.size;
    // Density changes only the pixels of images with non-scaling strokes.
    const float stroke_scale=metadata.non_scaling_stroke?output.stroke_scale:1.0f;
    if(natural.x<=0 || natural.y<=0)return false;
    const int raster_width=width>0?CLAMP(width,1,2048):natural.x;
    const int raster_height=height>0?CLAMP(height,1,2048):natural.y;
    const bool rerasterize=natural!=Size2i(raster_width,raster_height) || stroke_scale!=1;
    if(rerasterize)image=load_image(document,source,raster_width,raster_height,0,0,stroke_scale);
    else if(image.is_null())image=load_image(document,source);
    if (image.is_null()) return false;
    if (image->get_format() != Image::FORMAT_RGBA8) {
        image = image->duplicate();
        image->convert(Image::FORMAT_RGBA8);
    }
    const Vector<uint8_t> rgba = image->get_data();
    const int count = image->get_width() * image->get_height();
    if (pixels.resize(count * 4) != OK) return false;
    uint8_t *dst = pixels.ptrw();
    const uint8_t *src = rgba.ptr();
    for (int i = 0; i < count; ++i) {
        dst[i*4] = src[i*4+2]; dst[i*4+1] = src[i*4+1];
        dst[i*4+2] = src[i*4]; dst[i*4+3] = src[i*4+3];
    }
    output.width = image->get_width(); output.height = image->get_height();
    output.stride = output.width * 4; output.pixels = pixels.ptr(); output.length = pixels.size();
    // The scene asset owner now owns the copied pixels. Intrinsic metadata
    // survives, so another size request need not decode an unused base raster.
    release_decoded(source_key,rerasterize?Size2i(raster_width,raster_height):Size2i(),stroke_scale);
    return true;
}

Size2i HCSRNewestRasterResources::resolve_size(const Ref<HTMLDocument> &document, const String &source) {
    MutexLock lock(image_mutex);
    const String key = (document.is_valid() ? document->get_html_file() + "|" + document->get_resource_root() : String()) + "\n" + source;
    if (const SourceMetadata *cached = source_metadata.getptr(key)) return cached->size;
    Ref<Image> image = load_image(document, source);
    return image.is_valid() ? image->get_size() : Size2i();
}

int HCSRNewestRasterResources::resolve_orientation(const Ref<HTMLDocument> &document,const String &source) {
    MutexLock lock(image_mutex);
    const String key=(document.is_valid()?document->get_html_file()+"|"+document->get_resource_root():String())+"\n"+source;
    if(const SourceMetadata *cached=source_metadata.getptr(key))return cached->orientation;
    load_image(document,source);
    const SourceMetadata *metadata=source_metadata.getptr(key);
    return metadata?metadata->orientation:1;
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::resolve_image(const Ref<HTMLDocument> &document, const String &source, const Size2i &natural, const Size2 &display_size, float pixel_scale) {
	// Cache power-of-two reductions, not a new raster for every animated size.
	const String source_key = (document.is_valid() ? document->get_html_file() + "|" + document->get_resource_root() : String()) + "\n" + source;
    ImageKey key{source_key,0};
    Size2i pixels = natural;
    {
        // A non-scaling stroke keeps its CSS width, so the SVG is drawn again
        // for each displayed size instead of being stretched.
        MutexLock lock(image_mutex);
        const SourceMetadata *metadata = source_metadata.getptr(source_key);
        hcsr_svg_raster raster;
        if (metadata && metadata->non_scaling_stroke && hcsr_svg_select_raster(natural.x, natural.y,
                display_size.x, display_size.y, pixel_scale, 1, &raster)) {
            pixels = key.raster = Size2i(raster.width, raster.height);
            key.stroke_scale = raster.scale;
        }
    }
    const Vector2 physical_size = display_size * pixel_scale;
    const int level = key.level = hcsr_atlas_image_level(pixels.x,pixels.y,physical_size.x,physical_size.y);
    if(resolution_epoch)requested_images.insert(key);
	if (const Entry *existing = entries.getptr(key)) {
		return *existing;
	}
	Ref<Image> image;
	{
		MutexLock lock(image_mutex);
		image = load_image(document, source, key.raster.x, key.raster.y, 0, 0, key.stroke_scale);
		// The atlas owns the pixels after packing. Resolving the size also decoded the
		// natural raster, which a non-scaling stroke never draws.
		release_decoded(source_key, key.raster, key.stroke_scale);
	}
    Entry entry = pack_image(image, level);
    if (entry.page < 0) WARN_PRINT("hcsr_newest image unavailable or atlas capacity exceeded: " + source.left(100));
    entries.insert(key, entry);
    if(entry.atlas_failed)++failed_allocation_count;
    return entry;
}

void HCSRNewestRasterResources::retain_surfaces(const HashSet<uint64_t> &live) {
    Vector<SurfaceKey> retired;
    for (const auto &item : surface_entries) if (!live.has(item.key.identity)) retired.push_back(item.key);
    bool released=false;
    for (const auto &key : retired) {
        const Entry entry = surface_entries[key];
        released=release_entry(entry) || released;
        surface_entries.erase(key);
    }
    if(released)retry_failed_allocations();
}

bool HCSRNewestRasterResources::release_entry(const Entry &entry) {
    if(entry.atlas_failed)--failed_allocation_count;
    if(entry.page<=0)return false;
    return release_pool_entry(entry);
}

void HCSRNewestRasterResources::begin_asset_retention(const Ref<HTMLDocument> &document) {
    retention_prefix=(document.is_valid()?document->get_html_file()+"|"+document->get_resource_root():String())+"\n";
    live_images.clear();live_glyphs.clear();
}
void HCSRNewestRasterResources::retain_image_source(const String &source) {live_images.insert(retention_prefix+source);}
void HCSRNewestRasterResources::retain_glyph(const hcsr_glyph_material_t &glyph) {live_glyphs.insert({glyph.face,glyph.glyph,0});}
void HCSRNewestRasterResources::end_asset_retention() {
    bool released=false;
    {
        // An image measured for layout but never drawn has nothing to hand its pixels to.
        MutexLock lock(image_mutex);
        Vector<String> unused;
        for(const auto &item:decoded_sources)if(!live_images.has(item.key.get_slice("\nraster:",0)))unused.push_back(item.key);
        for(const String &key:unused)decoded_sources.erase(key);
    }
    for(const auto &item:entries)if(!live_images.has(item.key.source))retired_images.push_back(item.key);
    for(const auto &key:retired_images){released=release_entry(entries[key]) || released;entries.erase(key);}
    retired_images.clear();
    for(const auto &item:glyph_entries)if(!live_glyphs.has({item.key.face,item.key.glyph,0}))retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs){released=release_entry(glyph_entries[key]) || released;glyph_entries.erase(key);}
    retired_glyphs.clear();
    for(const auto &item:last_glyphs)if(!live_glyphs.has(item.key))retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs)last_glyphs.erase(key);
    retired_glyphs.clear();
    for(const auto &item:glyph_levels)if(!live_glyphs.has({item.key.face,item.key.glyph,0}))retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs)glyph_levels.erase(key);
    retired_glyphs.clear();
    int kept=0;
    for(int i=0;i<pending_glyphs.size();i++) {
        const PendingGlyph pending=pending_glyphs[i];
        if(live_glyphs.has({pending.key.face,pending.key.glyph,0}))pending_glyphs.write[kept++]=pending;
        else queued_glyphs.erase(pending.key);
    }
    pending_glyphs.resize(kept);
    live_images.clear();live_glyphs.clear();retention_prefix=String();
    if(released)retry_failed_allocations();
}

void HCSRNewestRasterResources::retry_failed_allocations() {
    // Capacity failure belongs to atlas residency, not asset validity. Retry
    // only after space is reclaimed; missing/empty assets stay cached.
    for(const auto &item:entries)if(item.value.atlas_failed)retired_images.push_back(item.key);
    for(const auto &key:retired_images)entries.erase(key);
    retired_images.clear();
    for(const auto &item:glyph_entries)if(item.value.atlas_failed)retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs)glyph_entries.erase(key);
    retired_glyphs.clear();
    Vector<SurfaceKey> retired;
    for(const auto &item:surface_entries)if(item.value.atlas_failed)retired.push_back(item.key);
    for(const auto &key:retired)surface_entries.erase(key);
    failed_allocation_count=0;
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::resolve_raster(const hcsr_raster_material_t &raster, const Vector2 &physical_size) {
    Entry entry;
    if (!raster.identity || !raster.pixels || !raster.width || !raster.height
        || raster.width > INT32_MAX / 4 || raster.stride != raster.width * 4
        || uint64_t(raster.stride) * raster.height > INT32_MAX) return entry;
    const int level = hcsr_atlas_image_level(raster.width,raster.height,physical_size.x,physical_size.y);
    const SurfaceKey key{ raster.identity, level };
    if(resolution_epoch)requested_surfaces.insert(key);
    if (const Entry *cached = surface_entries.getptr(key)) return *cached;
    hcsr_atlas_entry_t allocation{};
    if(hcsr_atlas_pack(atlas,reinterpret_cast<const uint32_t *>(raster.pixels),raster.width,raster.height,level,0,&allocation)==HCSR_OK) {
        entry.page=allocation.page+1;entry.rect=Rect2i(allocation.rect.x,allocation.rect.y,allocation.rect.width,allocation.rect.height);
        entry.natural_size=Size2i(raster.width,raster.height);track_entry(entry);
    } else entry.atlas_failed=true;
    surface_entries.insert(key, entry);
    if(entry.atlas_failed)++failed_allocation_count;
    return entry;
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::pack_image(Ref<Image> image,int level,bool glyph) {
    Entry entry;
    if(image.is_null()) return entry;
    entry.natural_size=image->get_size();image->convert(Image::FORMAT_RGBA8);
    const Vector<uint8_t> pixels=image->get_data();hcsr_atlas_entry_t allocation{};
    if(hcsr_atlas_pack(atlas,reinterpret_cast<const uint32_t *>(pixels.ptr()),image->get_width(),image->get_height(),level,2u|(glyph?1u:0u),&allocation)==HCSR_OK) {
        entry.page=allocation.page+1;entry.rect=Rect2i(allocation.rect.x,allocation.rect.y,allocation.rect.width,allocation.rect.height);track_entry(entry);
    } else entry.atlas_failed=true;
    return entry;
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::resolve_glyph(const hcsr_glyph_material_t &glyph, float scale) {
	uint32_t size_bits;
    memcpy(&size_bits, &glyph.font_size, sizeof(size_bits));
    const GlyphKey identity{ glyph.face, glyph.glyph, size_bits };
    bool exact = false;
    if (!resolution_epoch) return find_glyph(glyph, identity, scale, exact);
    RecentGlyph &recent = recent_glyphs[(glyph.glyph * 31 + uint32_t(glyph.face) * 7 + (size_bits >> 16)) & 255];
    if (!recent.valid || recent.scale != scale || !(recent.identity == identity)) {
        recent.entry = find_glyph(glyph, identity, scale, exact);
        recent.identity = identity; recent.scale = scale; recent.valid = exact;
    }
    return recent.entry;
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::find_glyph(const hcsr_glyph_material_t &glyph, const GlyphKey &identity, float scale, bool &exact) {
    if(resolution_epoch)requested_glyph_identities.insert(identity);
    const int *previous=glyph_levels.getptr(identity);
    const int level=hcsr_atlas_glyph_level(glyph.font_size,scale,previous?*previous:0);
    glyph_levels.insert(identity,level);
	const GlyphKey key{ glyph.face, glyph.glyph, uint32_t(level) };
	if(resolution_epoch)requested_glyphs.insert(key);
	const GlyphKey face_glyph{ glyph.face, glyph.glyph, 0 };
    if (const Entry *existing = glyph_entries.getptr(key)) {
        exact = existing->page >= 0;
        if (exact) return *existing;
        // A full atlas must not replace a valid lower-resolution glyph with a missing entry.
        if (const Entry *fallback = last_glyphs.getptr(face_glyph)) {
            if(resolution_epoch)requested_glyphs.insert({glyph.face,glyph.glyph,uint32_t(fallback->raster_size)});
            return *fallback;
        }
        return *existing;
    }
    if (const Entry *fallback = last_glyphs.getptr(face_glyph);
            fallback && hcsr_atlas_glyph_fallback_usable(glyph.font_size,scale,fallback->raster_size)) {
        if(resolution_epoch)requested_glyphs.insert({glyph.face,glyph.glyph,uint32_t(fallback->raster_size)});
        if (!queued_glyphs.has(key)) { pending_glyphs.push_back({ glyph, level, key }); queued_glyphs.insert(key, true); }
        return *fallback;
    }
    return rasterize_glyph(glyph, level);
}

HCSRNewestRasterResources::Entry HCSRNewestRasterResources::rasterize_glyph(const hcsr_glyph_material_t &glyph, int level) {
    const GlyphKey key{ glyph.face, glyph.glyph, uint32_t(level) };
    const GlyphKey face_glyph{ glyph.face, glyph.glyph, 0 };
	Entry entry;
    if(acquire_shared_glyph(key,entry)) {glyph_entries.insert(key,entry);last_glyphs.insert(face_glyph,entry);return entry;}
	entry.raster_size = level;
	TextServer *ts = TextServerManager::get_singleton()->get_primary_interface().ptr();
	const RID face = RID::from_uint64(glyph.face);
	const Vector2i size(level, 0);
	ts->font_render_glyph(face, size, glyph.glyph);
	const int texture = ts->font_get_glyph_texture_idx(face, size, glyph.glyph);
	if (texture < 0) { glyph_entries.insert(key, entry); return entry; }
	Ref<Image> source = ts->font_get_texture_image(face, size, texture);
	const Rect2i uv = ts->font_get_glyph_uv_rect(face, size, glyph.glyph);
	if (source.is_null() || !uv.has_area()) { glyph_entries.insert(key, entry); return entry; }
	entry.color_glyph = source->get_format() == Image::FORMAT_RGBA8;
	Ref<Image> image = source->get_region(uv);
	image->convert(Image::FORMAT_RGBA8);
	entry.glyph_offset = ts->font_get_glyph_offset(face, size, glyph.glyph);
    entry.glyph_size = ts->font_get_glyph_size(face, size, glyph.glyph);
	entry.natural_size = image->get_size();
    const Entry allocation = pack_image(image, 0, true);
    entry.lease = allocation.lease;
    entry.page = allocation.page;
    entry.rect = allocation.rect;
    entry.atlas_failed=allocation.atlas_failed;
    const Vector2 padding = entry.glyph_size / Vector2(entry.natural_size) * HCSR_ATLAS_GLYPH_PADDING;
    entry.glyph_offset -= padding;
    entry.glyph_size += padding * 2;
    if (entry.page >= 0) ++rasterized_glyphs;
	if (entry.page < 0) WARN_PRINT("HCSR glyph atlas capacity exceeded");
    share_glyph(key,entry);
	glyph_entries.insert(key, entry);
    if(entry.atlas_failed)++failed_allocation_count;
    if (entry.page >= 0) last_glyphs.insert(face_glyph, entry);
	return entry;
}

void HCSRNewestRasterResources::advance_rasterization() {
    // Upgrade previously seen glyphs incrementally; the old level remains visible meanwhile.
    for (int i = 0; i < 32 && !pending_glyphs.is_empty(); i++) {
        PendingGlyph pending = pending_glyphs[pending_glyphs.size() - 1];
        pending_glyphs.resize(pending_glyphs.size() - 1);
        queued_glyphs.erase(pending.key);
        rasterize_glyph(pending.glyph, pending.level);
    }
}

void HCSRNewestRasterResources::ensure_sampling_page() {} // Page zero is the permanent empty sampler.

void HCSRNewestRasterResources::begin_resolution_requests() {
    requested_images.clear();requested_glyphs.clear();requested_surfaces.clear();requested_glyph_identities.clear();resolution_epoch=true;
    for (RecentGlyph &recent : recent_glyphs) recent.valid = false;
}

void HCSRNewestRasterResources::end_resolution_requests() {
    // These are exact active requests, not a last-used timer or another cache.
    // Keep all simultaneously used sizes and any pending upgrade's fallback.
    // A successful scene preparation is the retirement boundary: no prepared
    // primitive may refer to a variant removed here.
    bool released=false;
    for(const auto &item:entries)if(!requested_images.has(item.key))retired_images.push_back(item.key);
    for(const auto &key:retired_images){released=release_entry(entries[key])||released;entries.erase(key);++retired_resolution_variants;}
    retired_images.clear();
    for(const auto &item:glyph_entries)if(!requested_glyphs.has(item.key))retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs){released=release_entry(glyph_entries[key])||released;glyph_entries.erase(key);++retired_resolution_variants;}
    retired_glyphs.clear();
    last_glyphs.clear();
    for(const auto &item:glyph_entries)if(item.value.page>=0) {
        const GlyphKey key{item.key.face,item.key.glyph,0};
        const Entry *old=last_glyphs.getptr(key);
        if(!old || old->raster_size<item.value.raster_size)last_glyphs.insert(key,item.value);
    }
    for(const auto &item:glyph_levels)if(!requested_glyph_identities.has(item.key))retired_glyphs.push_back(item.key);
    for(const auto &key:retired_glyphs)glyph_levels.erase(key);
    retired_glyphs.clear();
    int kept=0;
    for(int i=0;i<pending_glyphs.size();i++) {
        const PendingGlyph pending=pending_glyphs[i];
        if(requested_glyphs.has(pending.key))pending_glyphs.write[kept++]=pending;
        else queued_glyphs.erase(pending.key);
    }
    pending_glyphs.resize(kept);
    Vector<SurfaceKey> retired;
    for(const auto &item:surface_entries)if(!requested_surfaces.has(item.key))retired.push_back(item.key);
    for(const auto &key:retired){released=release_entry(surface_entries[key])||released;surface_entries.erase(key);++retired_resolution_variants;}
    resolution_epoch=false;
    requested_images.clear();requested_glyphs.clear();requested_surfaces.clear();requested_glyph_identities.clear();
    if(released)retry_failed_allocations();
}

Dictionary HCSRNewestRasterResources::get_statistics() const {
    Dictionary result=pool_statistics();
	// Diagnostics count appearance pages; the permanent empty sampler is not an atlas page.
	result["pages"] = MAX(0, hcsr_atlas_page_count(atlas));
	result["sources"] = entries.size() + glyph_entries.size() + surface_entries.size();
    result["image_entries"] = entries.size();
    result["glyph_entries"] = glyph_entries.size();
    result["failed_allocations"] = failed_allocation_count;
    result["retired_resolution_variants"] = int64_t(retired_resolution_variants);
    result["atlas_pixel_budget_bytes"] = int64_t(MAX_PAGES-1)*ATLAS_PAGE_SIZE*ATLAS_PAGE_SIZE*4;
    {
        MutexLock lock(image_mutex);
        result["decoded_images"] = decoded_images;
        uint64_t decoded_bytes=0;
        for(const auto &source:decoded_sources)if(source.value.is_valid())decoded_bytes+=source.value->get_data_size();
        result["decoded_source_pixel_bytes"] = decoded_bytes;
    }
    result["reused_surface_slots"] = hcsr_atlas_reused_slots(atlas);
    result["raster_surfaces"] = surface_entries.size();
    result["rasterized_glyphs"] = rasterized_glyphs;
    result["pending_glyphs"] = pending_glyphs.size();
    HashSet<int> glyph_page_ids; for(const auto &item:glyph_entries) if(item.value.page>0) glyph_page_ids.insert(item.value.page);
    const int glyph_pages=glyph_page_ids.size();
    result["glyph_pages"] = glyph_pages;
    result["page_size"] = ATLAS_PAGE_SIZE;
    result["shared_atlas_cpu_pixel_bytes"] = pool_context ? hcsr_atlas_resident_bytes(atlas) : uint64_t(0);
    result["atlas_cpu_pixel_bytes"] = pool_context ? uint64_t(0) : hcsr_atlas_resident_bytes(atlas);
    result["atlas_revision"] = int64_t(atlas_revision());
    int used_rows[MAX_PAGES] = {};
    int64_t packed_area = 0;
    Size2i largest_size;
    String largest_kind;
    auto include = [&](const Entry &entry, const char *kind) {
        if (entry.page <= 0 || entry.page >= MAX_PAGES || !entry.rect.has_area()) return;
        used_rows[entry.page] = MAX(used_rows[entry.page], entry.rect.position.y + entry.rect.size.y);
        const int64_t area = int64_t(entry.rect.size.x) * entry.rect.size.y;
        packed_area += area;
        if (area > int64_t(largest_size.x) * largest_size.y) { largest_size = entry.rect.size; largest_kind = kind; }
    };
    for (const auto &item : entries) include(item.value, "image");
    for (const auto &item : glyph_entries) include(item.value, "glyph");
    for (const auto &item : surface_entries) include(item.value, "surface");
    int total_rows = 0;
    PackedInt32Array rows_by_page;
    PackedInt32Array page_extents;
    for (int page = 1; page < page_count(); ++page) {
        total_rows += used_rows[page]; rows_by_page.push_back(used_rows[page]);
        page_extents.push_back(page_size(page).x);
    }
    result["atlas_used_rows"] = total_rows;
    result["atlas_used_rows_by_page"] = rows_by_page;
    result["atlas_page_sizes"] = page_extents;
    result["atlas_packed_area_pixels"] = packed_area;
    Dictionary largest;
    largest["w"] = largest_size.x;
    largest["h"] = largest_size.y;
    largest["kind"] = largest_kind;
    result["atlas_largest_entry"] = largest;
    return result;
}
