//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_NOISE_TEXTURE_2D_CHANNEL_4_H
#define GODOT_CPP_TEMPLATE_NOISE_TEXTURE_2D_CHANNEL_4_H

#include "godot_cpp/classes/texture2d.hpp"
#include "noise_per_channel.h"
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/noise.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>

#define VALIDATE_NOISES_SIZE(m_noises, m_retval)                            \
	ERR_FAIL_COND_V(                                                        \
			m_noises.size() < NoiseTexture2DChannel4::MIN_CHANNELS ||       \
					m_noises.size() > NoiseTexture2DChannel4::MAX_CHANNELS, \
			m_retval)

class NoiseTexture2DChannel4 : public godot::Texture2D {
	GDCLASS(NoiseTexture2DChannel4, godot::Texture2D)

public:
	static constexpr int32_t MIN_CHANNELS = 1;
	static constexpr int32_t MAX_CHANNELS = 4;

private:
	struct Snapshot {
		Snapshot(const godot::Size2i &size, const bool in_3_d_space, const bool generate_mipmaps,
				const bool as_normal_map, const float bump_strength, const godot::Ref<godot::Gradient> &color_ramp,
				const godot::TypedArray<NoisePerChannel> &noises) : size(size),
																	in_3d_space(in_3_d_space),
																	generate_mipmaps(generate_mipmaps),
																	as_normal_map(as_normal_map),
																	bump_strength(bump_strength),
																	color_ramp(color_ramp),
																	noises(noises) {}
		const godot::Size2i size;
		const bool in_3d_space;
		const bool generate_mipmaps;
		const bool as_normal_map;
		const float bump_strength;
		const godot::Ref<godot::Gradient> color_ramp;
		const godot::TypedArray<NoisePerChannel> noises;
	};

	Snapshot *m_snapshot = nullptr;
	godot::Ref<godot::Image> m_image;
	godot::WorkerThreadPool::TaskID m_current_task_id = godot::WorkerThreadPool::INVALID_TASK_ID;

	bool m_first_time = true;
	bool m_update_queued = false;
	bool m_regen_queued = false;

	mutable godot::RID m_texture;
	uint32_t m_flags = 0;

	godot::Size2i m_size = godot::Size2i(512, 512);
	bool m_in_3d_space = false;
	bool m_generate_mipmaps = true;
	bool m_as_normal_map = false;
	float m_bump_strength = 8.0;

	godot::Ref<godot::Gradient> m_color_ramp;
	godot::TypedArray<NoisePerChannel> m_noises;

	void _thread_done(const godot::Ref<godot::Image> &p_image);

	void _thread_function();

	void _queue_update();

	void _capture_snapshot();

	godot::Ref<godot::Image> _generate_texture();

	void _update_texture();

	void _set_texture_image(const godot::Ref<godot::Image> &p_image);

	static godot::Ref<godot::Image> _modulate_with_gradient(const godot::Ref<godot::Image> &p_image, const godot::Ref<godot::Gradient> &p_gradient);

protected:
	static void _bind_methods();

	void _validate_property(godot::PropertyInfo &p_property) const;

public:
	static godot::Image::Format expected_format(int p_size);

	static godot::Vector<godot::Ref<godot::Image>> custom_get_image(const godot::TypedArray<NoisePerChannel> &p_noises,
			int p_width, int p_height, int p_depth, bool p_in_3d_space);

	godot::Image::Format _get_format() const;

	godot::Ref<godot::Image> _get_image() const;

	int _get_width() const override;

	int _get_height() const override;

	int _get_mipmap_count() const;

	bool _has_mipmaps() const;

	bool _is_pixel_opaque(int p_x, int p_y) const override;

	bool _has_alpha() const override;

	void _draw(const godot::RID &p_to_canvas_item, const godot::Vector2 &p_pos, const godot::Color &p_modulate, bool p_transpose) const override;

	void _draw_rect(const godot::RID &p_to_canvas_item, const godot::Rect2 &p_rect, bool p_tile, const godot::Color &p_modulate, bool p_transpose) const override;

	void _draw_rect_region(const godot::RID &p_to_canvas_item, const godot::Rect2 &p_rect, const godot::Rect2 &p_src_rect, const godot::Color &p_modulate, bool p_transpose, bool p_clip_uv) const override;

	void set_noise_at(const godot::Ref<NoisePerChannel> &p_noise, int p_channel);

	void add_noise(const godot::Ref<NoisePerChannel> &p_noise);

	godot::Ref<NoisePerChannel> get_noise_at(int p_channel) const;

	void set_noises(const godot::TypedArray<NoisePerChannel> &p_noises);

	godot::TypedArray<NoisePerChannel> get_noises() const;

	void set_width(int p_width);

	void set_height(int p_height);

	int get_width() const;

	int get_height() const;

	void set_in_3d_space(bool p_enable);

	bool is_in_3d_space() const;

	void set_generate_mipmaps(bool p_enable);

	bool is_generating_mipmaps() const;

	void set_as_normal_map(bool p_as_normal_map);

	bool is_normal_map() const;

	void set_bump_strength(float p_bump_strength);

	float get_bump_strength() const;

	void set_color_ramp(const godot::Ref<godot::Gradient> &p_gradient);

	godot::Ref<godot::Gradient> get_color_ramp() const;

	NoiseTexture2DChannel4();

	~NoiseTexture2DChannel4() override;
};

#endif // GODOT_CPP_TEMPLATE_NOISE_TEXTURE_2D_CHANNEL_4_H