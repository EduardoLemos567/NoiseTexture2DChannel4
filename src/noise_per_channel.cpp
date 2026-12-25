//
// Created by eduardo on 23/12/2026.
//

#include "noise_per_channel.h"

#include <godot_cpp/classes/fast_noise_lite.hpp>

using namespace godot;

void NoisePerChannel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_noise", "noise"), &NoisePerChannel::set_noise);
	ClassDB::bind_method(D_METHOD("get_noise"), &NoisePerChannel::get_noise);

	ClassDB::bind_method(D_METHOD("set_seamless", "seamless"), &NoisePerChannel::set_seamless);
	ClassDB::bind_method(D_METHOD("is_seamless"), &NoisePerChannel::is_seamless);

	ClassDB::bind_method(D_METHOD("set_seamless_blend_skirt", "blend_skirt"), &NoisePerChannel::set_seamless_blend_skirt);
	ClassDB::bind_method(D_METHOD("get_seamless_blend_skirt"), &NoisePerChannel::get_seamless_blend_skirt);

	ClassDB::bind_method(D_METHOD("set_inverted", "inverted"), &NoisePerChannel::set_inverted);
	ClassDB::bind_method(D_METHOD("is_inverted"), &NoisePerChannel::is_inverted);

	ClassDB::bind_method(D_METHOD("set_normalized", "normalized"), &NoisePerChannel::set_normalized);
	ClassDB::bind_method(D_METHOD("is_normalized"), &NoisePerChannel::is_normalized);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "noise", PROPERTY_HINT_RESOURCE_TYPE, "Noise"), "set_noise", "get_noise");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "seamless"), "set_seamless", "is_seamless");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "seamless_blend_skirt",
						 PROPERTY_HINT_RANGE, "0,1,0.001"),
			"set_seamless_blend_skirt", "get_seamless_blend_skirt");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "inverted"), "set_inverted", "is_inverted");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "normalized"), "set_normalized", "is_normalized");
}

void NoisePerChannel::set_noise(const Ref<Noise> &p_noise) {
	if (m_noise == p_noise) {
		return;
	}

	const Callable cb = Callable(this, "emit_changed");

	if (const Ref<Noise> old_noise = m_noise; old_noise.is_valid())
		old_noise->disconnect("changed", cb);

	m_noise = p_noise;

	if (const Ref<Noise> new_noise = m_noise; new_noise.is_valid())
		new_noise->connect("changed", cb);

	emit_changed();
}

Ref<Noise> NoisePerChannel::get_noise() const {
	return m_noise;
}

void NoisePerChannel::set_seamless(const bool p_seamless) {
	if (m_seamless == p_seamless) {
		return;
	}
	m_seamless = p_seamless;
	emit_changed();
}

bool NoisePerChannel::is_seamless() const {
	return m_seamless;
}
void NoisePerChannel::set_seamless_blend_skirt(const real_t p_blend_skirt) {
	ERR_FAIL_COND(p_blend_skirt < 0 || p_blend_skirt > 1);

	if (p_blend_skirt == m_seamless_blend_skirt)
		return;

	m_seamless_blend_skirt = p_blend_skirt;
	emit_changed();
}
real_t NoisePerChannel::get_seamless_blend_skirt() const {
	return m_seamless_blend_skirt;
}
void NoisePerChannel::set_inverted(const bool p_inverted) {
	if (p_inverted == m_inverted)
		return;

	m_inverted = p_inverted;
	emit_changed();
}
bool NoisePerChannel::is_inverted() const {
	return m_inverted;
}
void NoisePerChannel::set_normalized(const bool p_normalized) {
	if (p_normalized == m_normalized)
		return;

	m_normalized = p_normalized;
	emit_changed();
}
bool NoisePerChannel::is_normalized() const {
	return m_normalized;
}
Ref<NoisePerChannel> NoisePerChannel::clone() const {
	Ref<NoisePerChannel> new_noise_per_channel;
	new_noise_per_channel.instantiate();
	if (m_noise.is_valid())
		new_noise_per_channel->set_noise(m_noise->duplicate(true));
	new_noise_per_channel->set_seamless(m_seamless);
	new_noise_per_channel->set_seamless_blend_skirt(m_seamless_blend_skirt);
	new_noise_per_channel->set_inverted(m_inverted);
	new_noise_per_channel->set_normalized(m_normalized);
	return new_noise_per_channel;
}