#include "noise_texture_2d_channel_4.h"

#include "apply_seamless.h"
#include "build_image.h"
#include "godot_cpp/classes/engine.hpp"
#include "godot_cpp/classes/rendering_server.hpp"

using namespace godot;

void NoiseTexture2DChannel4::_thread_done(const Ref<Image> &p_image) {
	if (m_current_task_id != WorkerThreadPool::INVALID_TASK_ID) {
		WorkerThreadPool::get_singleton()->wait_for_task_completion(
				m_current_task_id);
		m_current_task_id = WorkerThreadPool::INVALID_TASK_ID;
	}
	_set_texture_image(p_image);
	if (m_regen_queued) {
		const Callable cb = callable_mp(this, &NoiseTexture2DChannel4::_thread_function);
		m_current_task_id = WorkerThreadPool::get_singleton()->add_task(
				cb, false, "Noise Texture 2D 4 Channel Image generation");
		m_regen_queued = false;
	}
}

void NoiseTexture2DChannel4::_thread_function() {
	const Ref<Image> generated = _generate_texture(m_noises.duplicate());
	callable_mp(this, &NoiseTexture2DChannel4::_thread_done)
			.call_deferred(generated);
}

void NoiseTexture2DChannel4::_queue_update() {
	if (m_update_queued)
		return;

	m_update_queued = true;
	callable_mp(this, &NoiseTexture2DChannel4::_update_texture).call_deferred();
}

Ref<Image> NoiseTexture2DChannel4::_generate_texture(const TypedArray<Noise> &local_noises) const {
	Ref<Image> image;
	Vector<Ref<Image>> images;

	if (local_noises.is_empty() || (local_noises.size() > MAX_CHANNELS || local_noises.size() < MIN_CHANNELS))
		goto BUILD_INVALID_IMAGE;

	if (m_seamless)
		images = custom_get_seamless_image(local_noises, m_size.x, m_size.y, 1, m_invert, m_in_3d_space,
				m_seamless_blend_skirt, m_normalize);
	else
		images = custom_get_image(local_noises, m_size.x, m_size.y, 1, m_invert, m_in_3d_space, m_normalize);

	if (images.is_empty())
		goto BUILD_INVALID_IMAGE;

	image = images[0];

	if (!image.is_valid())
		goto BUILD_INVALID_IMAGE;

	if (local_noises.size() == 1) {
		if (m_as_normal_map)
			image->bump_map_to_normal_map(m_bump_strength);
		else if (!m_color_ramp.is_null())
			image = _modulate_with_gradient(image, m_color_ramp);
	}

	if (m_generate_mipmaps)
		image->generate_mipmaps();

	return image;

BUILD_INVALID_IMAGE:
	image = Image::create_empty(m_size.x, m_size.y, false, Image::FORMAT_RGBA8);
	image->fill(Color(1, 0, 1, 1));

	return image;
}

void NoiseTexture2DChannel4::_update_texture() {
	bool use_thread = true;
#ifndef THREADS_ENABLED
	use_thread = false;
#endif
	if (m_first_time) {
		use_thread = false;
		m_first_time = false;
	}

	if (use_thread) {
		if (m_current_task_id == WorkerThreadPool::INVALID_TASK_ID) {
			m_current_task_id = WorkerThreadPool::get_singleton()->add_task(
					callable_mp(this, &NoiseTexture2DChannel4::_thread_function), false,
					"Noise Texture 4Channel Image generation");
			m_regen_queued = false;
		} else
			m_regen_queued = true;
	} else {
		const Ref<Image> new_image = _generate_texture(m_noises);
		_set_texture_image(new_image);
	}
	m_update_queued = false;
}

void NoiseTexture2DChannel4::_set_texture_image(const Ref<Image> &p_image) {
	m_image = p_image;

	if (m_image.is_valid()) {
		if (m_texture.is_valid()) {
			const RID new_texture =
					RenderingServer::get_singleton()->texture_2d_create(m_image);
			if (new_texture.is_valid())
				RenderingServer::get_singleton()->texture_replace(m_texture, new_texture);
			else
				ERR_PRINT("Failed to create new m_texture from generated image1.");
		} else {
			m_texture = RenderingServer::get_singleton()->texture_2d_create(m_image);
			if (!m_texture.is_valid())
				ERR_PRINT("Failed to create new m_texture from generated image2.");
		}
		RenderingServer::get_singleton()->texture_set_path(m_texture, get_path());
	}

	emit_changed();
}

Ref<Image>
NoiseTexture2DChannel4::_modulate_with_gradient(const Ref<Image> &p_image,
		const Ref<Gradient> &p_gradient) {
	const int width = p_image->get_width();
	const int height = p_image->get_height();

	Ref<Image> new_image =
			Image::create_empty(width, height, false, Image::FORMAT_RGBA8);

	for (int row = 0; row < height; row++) {
		for (int col = 0; col < width; col++) {
			Color pixel_color = p_image->get_pixel(col, row);
			Color ramp_color = p_gradient->sample(pixel_color.get_luminance());
			new_image->set_pixel(col, row, ramp_color);
		}
	}

	return new_image;
}

void NoiseTexture2DChannel4::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_width2"),
			&NoiseTexture2DChannel4::get_width);
	ClassDB::bind_method(D_METHOD("get_height2"),
			&NoiseTexture2DChannel4::get_height);
	ClassDB::bind_method(D_METHOD("set_width", "width"),
			&NoiseTexture2DChannel4::set_width);
	ClassDB::bind_method(D_METHOD("set_height", "height"),
			&NoiseTexture2DChannel4::set_height);

	ClassDB::bind_method(D_METHOD("set_generate_mipmaps", "enable"),
			&NoiseTexture2DChannel4::set_generate_mipmaps);
	ClassDB::bind_method(D_METHOD("is_generating_mipmaps"),
			&NoiseTexture2DChannel4::is_generating_mipmaps);

	ClassDB::bind_method(D_METHOD("set_noise_at", "noise", "channel"),
			&NoiseTexture2DChannel4::set_noise_at);
	ClassDB::bind_method(D_METHOD("get_noise_at", "channel"),
			&NoiseTexture2DChannel4::get_noise_at);

	ClassDB::bind_method(D_METHOD("set_noises", "noises"),
			&NoiseTexture2DChannel4::set_noises);
	ClassDB::bind_method(D_METHOD("get_noises"),
			&NoiseTexture2DChannel4::get_noises);

	ClassDB::bind_method(D_METHOD("set_color_ramp", "gradient"),
			&NoiseTexture2DChannel4::set_color_ramp);
	ClassDB::bind_method(D_METHOD("get_color_ramp"),
			&NoiseTexture2DChannel4::get_color_ramp);

	ClassDB::bind_method(D_METHOD("set_seamless", "seamless"),
			&NoiseTexture2DChannel4::set_seamless);
	ClassDB::bind_method(D_METHOD("get_seamless"),
			&NoiseTexture2DChannel4::get_seamless);

	ClassDB::bind_method(D_METHOD("set_invert", "invert"),
			&NoiseTexture2DChannel4::set_invert);
	ClassDB::bind_method(D_METHOD("get_invert"),
			&NoiseTexture2DChannel4::get_invert);

	ClassDB::bind_method(D_METHOD("set_in_3d_space", "enable"),
			&NoiseTexture2DChannel4::set_in_3d_space);
	ClassDB::bind_method(D_METHOD("is_in_3d_space"),
			&NoiseTexture2DChannel4::is_in_3d_space);

	ClassDB::bind_method(D_METHOD("set_as_normal_map", "as_normal_map"),
			&NoiseTexture2DChannel4::set_as_normal_map);
	ClassDB::bind_method(D_METHOD("is_normal_map"),
			&NoiseTexture2DChannel4::is_normal_map);

	ClassDB::bind_method(D_METHOD("set_normalize", "normalize"),
			&NoiseTexture2DChannel4::set_normalize);
	ClassDB::bind_method(D_METHOD("is_normalized"),
			&NoiseTexture2DChannel4::is_normalized);

	ClassDB::bind_method(
			D_METHOD("set_seamless_blend_skirt", "seamless_blend_skirt"),
			&NoiseTexture2DChannel4::set_seamless_blend_skirt);
	ClassDB::bind_method(D_METHOD("get_seamless_blend_skirt"),
			&NoiseTexture2DChannel4::get_seamless_blend_skirt);

	ClassDB::bind_method(D_METHOD("set_bump_strength", "bump_strength"),
			&NoiseTexture2DChannel4::set_bump_strength);
	ClassDB::bind_method(D_METHOD("get_bump_strength"),
			&NoiseTexture2DChannel4::get_bump_strength);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "width", PROPERTY_HINT_RANGE,
						 "1,2048,1,or_greater,suffix:px"),
			"set_width", "get_width2");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "height", PROPERTY_HINT_RANGE,
						 "1,2048,1,or_greater,suffix:px"),
			"set_height", "get_height2");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "generate_mipmaps"),
			"set_generate_mipmaps", "is_generating_mipmaps");
	ADD_PROPERTY(
			PropertyInfo(Variant::ARRAY, "noises", PROPERTY_HINT_ARRAY_TYPE, "Noise"),
			"set_noises", "get_noises");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "color_ramp",
						 PROPERTY_HINT_RESOURCE_TYPE,
						 Gradient::get_class_static()),
			"set_color_ramp", "get_color_ramp");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "seamless"), "set_seamless",
			"get_seamless");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "invert"), "set_invert",
			"get_invert");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "in_3d_space"), "set_in_3d_space",
			"is_in_3d_space");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "as_normal_map"),
			"set_as_normal_map", "is_normal_map");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "normalize"), "set_normalize",
			"is_normalized");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "seamless_blend_skirt",
						 PROPERTY_HINT_RANGE, "0,1,0.001"),
			"set_seamless_blend_skirt", "get_seamless_blend_skirt");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bump_strength",
						 PROPERTY_HINT_RANGE, "0,32,0.1,or_greater"),
			"set_bump_strength", "get_bump_strength");
}

void NoiseTexture2DChannel4::_validate_property(
		PropertyInfo &p_property) const {
	if (!Engine::get_singleton()->is_editor_hint())
		return;

	if (p_property.name == StringName("bump_strength") && !m_as_normal_map)
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	else if (p_property.name == StringName("seamless_blend_skirt") &&
			!m_seamless)
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	else if (p_property.name == StringName("color_ramp") && (m_noises.size() > 1 || m_as_normal_map))
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	else if (p_property.name == StringName("as_normal_map") && (m_noises.size() > 1 || m_color_ramp.is_valid()))
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
}

Image::Format NoiseTexture2DChannel4::expected_format(const int p_size) {
	switch (p_size) {
		case 1:
			return Image::FORMAT_L8;
		case 2:
			return Image::FORMAT_RG8;
		case 3:
			return Image::FORMAT_RGB8;
		case 4:
			return Image::FORMAT_RGBA8;
		default:
			ERR_FAIL_V_EDMSG(Image::FORMAT_MAX,
					"NoiseTexture2DChannel4 supports only 1 to 4 channels.");
	}
}

Vector<Ref<Image>> NoiseTexture2DChannel4::custom_get_seamless_image(const TypedArray<Noise> &p_noises, const int p_width, const int p_height, const int p_depth, const bool p_invert, const bool p_in_3d_space, const real_t p_seamless_blend_skirt, const bool p_normalize) {
	VALIDATE_NOISES_SIZE(p_noises, Vector<Ref<Image>>());
	ERR_FAIL_COND_V(p_width <= 0 || p_height <= 0 || p_depth <= 0, Vector<Ref<Image>>());

	const int skirt_width = MAX(1, p_width * p_seamless_blend_skirt);
	const int skirt_height = MAX(1, p_height * p_seamless_blend_skirt);
	const int skirt_depth = MAX(1, p_depth * p_seamless_blend_skirt);

	const int src_width = p_width + skirt_width;
	const int src_height = p_height + skirt_height;
	const int src_depth = p_depth + skirt_depth;

	Vector<Ref<Image>> images = BuildImage::run(p_noises, src_width, src_height, src_depth, p_invert, p_in_3d_space, p_normalize);

	if (images.is_empty())
		return images;

	Vector<Ref<Image>> seamless_images = ApplySeamless::run(images, p_width, p_height, p_depth, p_seamless_blend_skirt);

	return seamless_images;
}

Vector<Ref<Image>> NoiseTexture2DChannel4::custom_get_image(const TypedArray<Noise> &p_noises, const int p_width, const int p_height, const int p_depth, const bool p_invert, const bool p_in_3d_space, const bool p_normalize) {
	VALIDATE_NOISES_SIZE(p_noises, Vector<Ref<Image>>());

	Vector<Ref<Image>> images = BuildImage::run(p_noises, p_width, p_height, p_depth, p_invert, p_in_3d_space, p_normalize);

	return images;
}

Image::Format NoiseTexture2DChannel4::_get_format() const {
	return m_image->get_format();
}

Ref<Image> NoiseTexture2DChannel4::_get_image() const { return m_image; }

int NoiseTexture2DChannel4::_get_width() const { return m_size.x; }

int NoiseTexture2DChannel4::_get_height() const { return m_size.y; }

int NoiseTexture2DChannel4::_get_mipmap_count() const {
	return m_image->get_mipmap_count();
}

bool NoiseTexture2DChannel4::_has_mipmaps() const {
	return m_image->has_mipmaps();
}

bool NoiseTexture2DChannel4::_is_pixel_opaque(const int p_x, const int p_y) const {
	return m_image->get_pixel(p_x, p_y).a >= 1.0f;
}

bool NoiseTexture2DChannel4::_has_alpha() const {
	const int noises_count = m_noises.size();
	return noises_count == 4 || (noises_count == 1 && m_color_ramp.is_valid());
}

void NoiseTexture2DChannel4::_draw(const RID &p_to_canvas_item, const Vector2 &p_pos, const Color &p_modulate, const bool p_transpose) const {
	if (!m_texture.is_valid())
		return;

	const Rect2 rect(p_pos, m_size);
	RenderingServer::get_singleton()->canvas_item_add_texture_rect(p_to_canvas_item, rect, m_texture, false, p_modulate, p_transpose);
}

void NoiseTexture2DChannel4::_draw_rect(const RID &p_to_canvas_item, const Rect2 &p_rect, const bool p_tile, const Color &p_modulate, const bool p_transpose) const {
	if (!m_texture.is_valid())
		return;

	RenderingServer::get_singleton()->canvas_item_add_texture_rect(p_to_canvas_item, p_rect, m_texture, p_tile, p_modulate, p_transpose);
}

void NoiseTexture2DChannel4::_draw_rect_region(const RID &p_to_canvas_item, const Rect2 &p_rect, const Rect2 &p_src_rect, const Color &p_modulate, const bool p_transpose, const bool p_clip_uv) const {
	// Note: check godot-cpp's exact _draw_rect_region signature in your version's Texture2D header
	if (!m_texture.is_valid())
		return;

	RenderingServer::get_singleton()->canvas_item_add_texture_rect_region(p_to_canvas_item, p_rect, m_texture, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

void NoiseTexture2DChannel4::set_noise_at(const Ref<Noise> &p_noise,
		const int p_channel) {
	const Ref<Noise> pre_existing = m_noises[p_channel];

	if (pre_existing == p_noise)
		return;

	const Callable cb = callable_mp(this, &NoiseTexture2DChannel4::_queue_update);

	if (pre_existing.is_valid())
		pre_existing->disconnect("changed", cb);

	m_noises[p_channel] = p_noise;

	if (p_noise.is_valid())
		p_noise->connect("changed", cb);

	_queue_update();
}

void NoiseTexture2DChannel4::add_noise(const Ref<Noise> &p_noise) {
	ERR_FAIL_COND(m_noises.size() >= MAX_CHANNELS);
	ERR_FAIL_COND(p_noise.is_null());

	m_noises.append(p_noise);

	_queue_update();
	notify_property_list_changed();
}

Ref<Noise> NoiseTexture2DChannel4::get_noise_at(const int p_channel) const {
	ERR_FAIL_INDEX_V(p_channel, m_noises.size(), Ref<Noise>());
	return m_noises[p_channel];
}

void NoiseTexture2DChannel4::set_noises(const TypedArray<Noise> &p_noises) {
	ERR_FAIL_COND(p_noises.size() > MAX_CHANNELS);

	TypedArray<Noise> new_noises = p_noises.duplicate();

	const Callable cb = callable_mp(this, &NoiseTexture2DChannel4::_queue_update);

	for (int i = 0; i < m_noises.size(); ++i) {
		if (Ref<Noise> old_noise = m_noises[i]; old_noise.is_valid())
			old_noise->disconnect("changed", cb);
	}

	m_noises = p_noises;

	for (int i = 0; i < m_noises.size(); ++i) {
		if (Ref<Noise> new_noise = m_noises[i]; new_noise.is_valid())
			new_noise->connect("changed", cb);
	}

	_queue_update();
	notify_property_list_changed();
}

TypedArray<Noise> NoiseTexture2DChannel4::get_noises() const {
	return m_noises.duplicate();
}

void NoiseTexture2DChannel4::set_width(const int p_width) {
	ERR_FAIL_COND(p_width <= 0);
	if (p_width == m_size.x)
		return;

	m_size.x = p_width;

	_queue_update();
}

void NoiseTexture2DChannel4::set_height(const int p_height) {
	ERR_FAIL_COND(p_height <= 0);

	if (p_height == m_size.y)
		return;

	m_size.y = p_height;

	_queue_update();
}

int NoiseTexture2DChannel4::get_width() const { return m_size.x; }

int NoiseTexture2DChannel4::get_height() const { return m_size.y; }

void NoiseTexture2DChannel4::set_invert(const bool p_invert) {
	if (p_invert == m_invert)
		return;

	m_invert = p_invert;

	_queue_update();
}

bool NoiseTexture2DChannel4::get_invert() const { return m_invert; }

void NoiseTexture2DChannel4::set_in_3d_space(const bool p_enable) {
	if (p_enable == m_in_3d_space)
		return;

	m_in_3d_space = p_enable;

	_queue_update();
}

bool NoiseTexture2DChannel4::is_in_3d_space() const { return m_in_3d_space; }

void NoiseTexture2DChannel4::set_generate_mipmaps(const bool p_enable) {
	if (p_enable == m_generate_mipmaps)
		return;

	m_generate_mipmaps = p_enable;

	_queue_update();
}

bool NoiseTexture2DChannel4::is_generating_mipmaps() const {
	return m_generate_mipmaps;
}

void NoiseTexture2DChannel4::set_seamless(const bool p_seamless) {
	if (p_seamless == m_seamless)
		return;

	m_seamless = p_seamless;

	_queue_update();
	notify_property_list_changed();
}

bool NoiseTexture2DChannel4::get_seamless() const { return m_seamless; }

void NoiseTexture2DChannel4::set_seamless_blend_skirt(const real_t p_blend_skirt) {
	ERR_FAIL_COND(p_blend_skirt < 0 || p_blend_skirt > 1);

	if (p_blend_skirt == m_seamless_blend_skirt)
		return;

	m_seamless_blend_skirt = p_blend_skirt;

	_queue_update();
}

real_t NoiseTexture2DChannel4::get_seamless_blend_skirt() const {
	return m_seamless_blend_skirt;
}

void NoiseTexture2DChannel4::set_as_normal_map(const bool p_as_normal_map) {
	if (p_as_normal_map == m_as_normal_map)
		return;

	m_as_normal_map = p_as_normal_map;

	_queue_update();
	notify_property_list_changed();
}

bool NoiseTexture2DChannel4::is_normal_map() const { return m_as_normal_map; }

void NoiseTexture2DChannel4::set_bump_strength(const float p_bump_strength) {
	if (p_bump_strength == m_bump_strength)
		return;

	m_bump_strength = p_bump_strength;

	if (m_as_normal_map)
		_queue_update();
}

float NoiseTexture2DChannel4::get_bump_strength() const {
	return m_bump_strength;
}

void NoiseTexture2DChannel4::set_normalize(const bool p_normalize) {
	if (m_normalize == p_normalize)
		return;

	m_normalize = p_normalize;

	_queue_update();
}

bool NoiseTexture2DChannel4::is_normalized() const { return m_normalize; }

void NoiseTexture2DChannel4::set_color_ramp(const Ref<Gradient> &p_gradient) {
	if (p_gradient == m_color_ramp)
		return;

	const Callable cb = callable_mp(this, &NoiseTexture2DChannel4::_queue_update);

	if (m_color_ramp.is_valid())
		m_color_ramp->disconnect("changed", cb);

	m_color_ramp = p_gradient;

	if (m_color_ramp.is_valid())
		m_color_ramp->connect("changed", cb);

	_queue_update();
}

Ref<Gradient> NoiseTexture2DChannel4::get_color_ramp() const {
	return m_color_ramp;
}

NoiseTexture2DChannel4::NoiseTexture2DChannel4() {
	m_noises = TypedArray<Noise>();

	_queue_update();
}

NoiseTexture2DChannel4::~NoiseTexture2DChannel4() {
	ERR_FAIL_NULL(RenderingServer::get_singleton());
	if (m_texture.is_valid())
		RenderingServer::get_singleton()->free_rid(m_texture);

	if (m_current_task_id != WorkerThreadPool::INVALID_TASK_ID) {
		m_regen_queued = false;
		WorkerThreadPool::get_singleton()->wait_for_task_completion(
				m_current_task_id);
	}
}