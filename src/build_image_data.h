//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_BUILD_IMAGE_DATA_H
#define GODOT_CPP_TEMPLATE_BUILD_IMAGE_DATA_H

#include "godot_cpp/classes/image.hpp"
#include "godot_cpp/classes/noise.hpp"
#include "noise_per_channel.h"

namespace BuildImageData {

godot::Vector<godot::PackedByteArray> run_single(const godot::Ref<NoisePerChannel> &p_noise, int p_width, int p_height, int p_depth, bool p_in_3d_space);
godot::Vector<godot::Ref<godot::Image>> combine_channels(const godot::Vector<godot::Vector<godot::PackedByteArray>> &data_arrays, int p_width, int p_height, int p_depth);

} //namespace BuildImageData

#endif
