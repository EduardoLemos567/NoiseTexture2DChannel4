//
// Created by eduardo on 23/12/2026.
//

#ifndef NOISETEXTURE2DCHANNEL4_NOISE_PER_CHANNEL_H
#define NOISETEXTURE2DCHANNEL4_NOISE_PER_CHANNEL_H

#include <godot_cpp/classes/noise.hpp>
#include <godot_cpp/classes/resource.hpp>

class NoisePerChannel : public godot::Resource {
	GDCLASS(NoisePerChannel, godot::Resource);

	godot::Ref<godot::Noise> m_noise;
	bool m_seamless = false;
	real_t m_seamless_blend_skirt = 0.1;
	bool m_inverted = false;
	bool m_normalized = true;

protected:
	static void _bind_methods();

public:
	void set_noise(const godot::Ref<godot::Noise> &p_noise);
	godot::Ref<godot::Noise> get_noise() const;

	void set_seamless(bool p_seamless);
	bool is_seamless() const;

	void set_seamless_blend_skirt(real_t p_blend_skirt);
	real_t get_seamless_blend_skirt() const;

	void set_inverted(bool p_inverted);
	bool is_inverted() const;

	void set_normalized(bool p_normalized);
	bool is_normalized() const;

	godot::Ref<NoisePerChannel> clone() const;
};

#endif //NOISETEXTURE2DCHANNEL4_NOISE_PER_CHANNEL_H
