/**************************************************************************/
/*  ecs_batch_drawing.h                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/
#pragma once

#include "core/math/transform_3d.h"
#include "core/object/external_values.h"
#include "core/templates/local_vector.h"
#include "scene/3d/visual_instance_3d.h"
#include "scene/resources/material.h"
#include "scene/resources/mesh.h"

class MeshInstance3D;

// Something drawn that belongs to one object of a batch: the object itself or a
// node below it.
struct ECSDrawnPart {
	VisualInstance3D *node = nullptr;
	Transform3D local; // Its place relative to the object.
	bool has_offset = false;
	bool is_unscaled = false; // Lights ignore the scale of what they belong to.
	bool visible = true;
	int drawing = -1; // -1: it cannot be drawn together with others, so it keeps its own instance.
	float parameters[4] = {}; // Instance shader parameters.
};

// Draws the equal meshes of many objects at once.
class ECSBatchDrawing {
public:
	struct Entry {
		int row = 0;
		const ECSDrawnPart *part = nullptr;
	};

private:
	struct Drawing {
		Ref<Mesh> mesh;
		Ref<Material> material_override;
		uint32_t layers = 1;
		RSE::ShadowCastingSetting shadows = RSE::SHADOW_CASTING_SETTING_ON;
		bool possible = false; // False: these must be drawn one by one.

		// What decided that. It may change later.
		struct Used {
			Ref<Material> material;
			Ref<Shader> shader;
			String code;
			bool is_plain = false;
		};
		LocalVector<Used> used;
		int blend_shapes = 0;

		// Materials with instance parameters need another shader when drawn together.
		Ref<ShaderMaterial> original;
		RID material;
		RID shader;
		LocalVector<StringName> uniforms;
		LocalVector<Variant> uniform_values;
		LocalVector<StringName> parameters;

		RID instance;
		RID multimesh;
		int capacity = 0;
		LocalVector<Entry> entries;
		bool is_whole = false; // One entry for every row, without an offset.
	};
	LocalVector<Drawing> drawings;
	LocalVector<Entry> own;
	RID scenario;

	static LocalVector<Drawing::Used> _get_used(const Drawing &p_drawing);
	void _prepare(Drawing &r_drawing);
	bool _use_material(Drawing &r_drawing, const Ref<Material> &p_material, bool p_is_only);
	void _update_material(Drawing &r_drawing);
	static void _free(Drawing &r_drawing);

public:
	// Returns why a node cannot be below an object of a batch, or be one.
	static String check_node(const Node3D *p_node, bool p_is_below);
	// Finds everything to draw. Fails if there is something that must notice each move.
	static String find_nodes(Node3D *p_object, LocalVector<Node3D *> &r_followers, LocalVector<ECSDrawnPart> &r_parts);

	void set_scenario(RID p_scenario) { scenario = p_scenario; }
	// Takes the drawing over from the nodes, and gives it back.
	void take(LocalVector<ECSDrawnPart> &r_parts, const Vector3 &p_scale, ExternalValues *p_owner, int p_id);
	void give_back(LocalVector<ECSDrawnPart> &r_parts);
	void read_parameters(LocalVector<ECSDrawnPart> &r_parts) const;

	// Whether the meshes and materials are still what `take()` saw.
	bool is_current() const;
	void clear_entries();
	void add_entry(int p_row, const ECSDrawnPart &p_part);
	void finish_entries(int p_rows);
	// `p_transforms` has 16 values for each row: three rows of a matrix, then four unused ones.
	void draw(const Vector<float> &p_transforms, const AABB &p_places, float p_largest_scale, const Transform3D &p_parent);
	void clear();

	~ECSBatchDrawing() { clear(); }
};
