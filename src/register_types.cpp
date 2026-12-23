#include "register_types.h"

#include "noise_texture_2d_channel_4.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

void initialize_noise_texture_2d_channel_4_module(const ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(NoisePerChannel);
		GDREGISTER_CLASS(NoiseTexture2DChannel4);
	}
}

void uninitialize_noise_texture_2d_channel_4_module(const ModuleInitializationLevel p_level) {
}

extern "C" {
GDExtensionBool GDE_EXPORT noise_texture_2d_channel_4_library_init(
		const GDExtensionInterfaceGetProcAddress p_get_proc_address,
		const GDExtensionClassLibraryPtr p_library,
		GDExtensionInitialization *r_initialization) {
	const GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_noise_texture_2d_channel_4_module);
	init_obj.register_terminator(uninitialize_noise_texture_2d_channel_4_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
} // extern "C"