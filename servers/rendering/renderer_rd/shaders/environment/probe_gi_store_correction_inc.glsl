// Stores the exact light of one pixel of each block, see probe_gi_correction.glsl. Needs probe_gi_surface_inc.glsl and the data of the pass.

layout(set = 0, binding = 25) uniform texture2D previous_exact_light; // A is how many frames were averaged.
layout(set = 0, binding = 26) uniform texture2D previous_rough_light;
layout(set = 0, binding = 27) uniform utexture2D previous_surface;
layout(rgba16f, set = 0, binding = 28) uniform restrict writeonly image2D dest_exact_light;
layout(rgba16f, set = 0, binding = 29) uniform restrict writeonly image2D dest_rough_light;
layout(r32ui, set = 0, binding = 30) uniform restrict writeonly uimage2D dest_surface;

// Averages the light with the previous frames.
void store_correction(ivec2 texel, vec3 position, vec3 normal, float pixel_size, vec3 view, vec3 exact, vec3 rough) {
	vec4 world = vec4(position, 1.0);
	float w = dot(params.previous_w, world);
	vec4 history_exact = vec4(0.0);
	vec3 history_rough = vec3(0.0);
	float total = 0.0;
	if (w > 0.0) {
		vec2 pixel = (vec2(dot(params.previous_x, world), dot(params.previous_y, world)) / w * 0.5 + 0.5) * vec2(scene_data.screen_size) - 0.5;
		pixel = ((sc_half_res ? pixel * 0.5 : pixel) - float(CORRECTION_BLOCK_SIZE / 2)) / float(CORRECTION_BLOCK_SIZE);
		ivec2 base = ivec2(floor(pixel));
		vec2 alpha = pixel - vec2(base);
		float depth = dot(params.previous_depth, world);
		// Neighbor texels of a surface seen from the side have very different depths.
		float tolerance = (depth * 0.003 + pixel_size * float(CORRECTION_BLOCK_SIZE) * (sc_half_res ? 2.0 : 1.0)) / max(-dot(view, normal), 0.1);
		for (int i = 0; i < 4; i++) {
			ivec2 offset = (ivec2(i) >> ivec2(0, 1)) & 1;
			ivec2 p = base + offset;
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, textureSize(previous_surface, 0)))) {
				continue;
			}
			uint surface = texelFetch(previous_surface, p, 0).r;
			if (surface == 0 || abs(unpack_depth(surface) - depth) > tolerance || dot(unpack_normal(surface), normal) < 0.8) {
				continue; // Another surface was here.
			}
			vec2 weights = mix(1.0 - alpha, alpha, vec2(offset));
			float weight = weights.x * weights.y;
			history_exact += texelFetch(previous_exact_light, p, 0) * weight;
			history_rough += texelFetch(previous_rough_light, p, 0).rgb * weight;
			total += weight;
		}
	}
	float frames = 1.0;
	if (total > 0.01) {
		frames = min(history_exact.a / total + 1.0, float(CORRECTION_MAX_FRAMES));
		exact = mix(history_exact.rgb / total, exact, 1.0 / frames);
		rough = mix(history_rough / total, rough, 1.0 / frames);
	}
	imageStore(dest_exact_light, texel, vec4(exact, frames));
	imageStore(dest_rough_light, texel, vec4(rough, 1.0));
	imageStore(dest_surface, texel, uvec4(pack_surface(dot(position - scene_data.cam_transform[3].xyz, -scene_data.cam_transform[2].xyz), normal)));
}
