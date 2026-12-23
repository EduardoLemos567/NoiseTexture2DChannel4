//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H
#define GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H

#include "godot_cpp/classes/image.hpp"
#include "godot_cpp/classes/ref.hpp"
#include "godot_cpp/templates/vector.hpp"
#include "noise_per_channel.h"

namespace ApplySeamless {

godot::Vector<godot::PackedByteArray> run_single(const godot::Ref<NoisePerChannel> &p_noise, const godot::Vector<godot::PackedByteArray> &p_src, int p_width, int p_height, int p_depth);

} //namespace ApplySeamless

#endif //GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H
