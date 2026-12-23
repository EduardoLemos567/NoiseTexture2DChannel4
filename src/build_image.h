//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_BUILD_IMAGE_H
#define GODOT_CPP_TEMPLATE_BUILD_IMAGE_H

#include "godot_cpp/classes/noise.hpp"

namespace BuildImage {

godot::Vector<godot::Ref<godot::Image>> run(godot::TypedArray<godot::Noise> p_noises, int p_width, int p_height, int p_depth, bool p_invert, bool p_in_3d_space, bool p_normalize);

};

#endif //GODOT_CPP_TEMPLATE_BUILD_IMAGE_H
