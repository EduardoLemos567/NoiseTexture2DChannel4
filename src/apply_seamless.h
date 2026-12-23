//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H
#define GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H

#include "godot_cpp/classes/image.hpp"
#include "godot_cpp/classes/ref.hpp"
#include "godot_cpp/templates/vector.hpp"

namespace ApplySeamless {

godot::Vector<godot::Ref<godot::Image>> run(const godot::Vector<godot::Ref<godot::Image>> &p_src, int p_width, int p_height, int p_depth, real_t p_blend_skirt);

}

#endif //GODOT_CPP_TEMPLATE_APPLY_SEAMLESS_H
