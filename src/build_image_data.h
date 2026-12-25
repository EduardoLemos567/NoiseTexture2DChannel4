//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_BUILD_IMAGE_DATA_H
#define GODOT_CPP_TEMPLATE_BUILD_IMAGE_DATA_H

#include "godot_cpp/classes/image.hpp"
#include "godot_cpp/classes/noise.hpp"
#include "helper.h"
#include "noise_per_channel.h"

namespace BuildImageData {

struct BuildImageTask {
	const godot::TypedArray<NoisePerChannel> noises;
	const int width;
	const int height;
	const int depth;
	const bool in_3d_space;
	godot::Vector<godot::PackedByteArray> *result_arrays;
	const int result_arrays_size;
	static void process_each(void *p_user_data, uint32_t p_channel);
};

godot::Vector<godot::Ref<godot::Image>> combine_channels(const godot::Vector<godot::Vector<godot::PackedByteArray>> &data_arrays, int p_width, int p_height, int p_depth);

} //namespace BuildImageData

#endif
