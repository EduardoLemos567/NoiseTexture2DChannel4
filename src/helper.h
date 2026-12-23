//
// Created by eduardo on 21/12/2026.
//

#ifndef GODOT_CPP_TEMPLATE_HELPER_H
#define GODOT_CPP_TEMPLATE_HELPER_H

#include "godot_cpp/classes/os.hpp"
#include "godot_cpp/classes/worker_thread_pool.hpp"
#include <chrono>

#if DEBUG_ENABLED
#define PROFILE_TIME 1
#endif

namespace Helper {
#if PROFILE_TIME
struct ScopedTimer {
	godot::String label;
	std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

	~ScopedTimer() {
		const auto end = std::chrono::steady_clock::now();
		const auto ms = std::chrono::duration<double, std::milli>(end - start).count();
		godot::print_line(label + ": " + godot::String::num(ms) + " ms");
	}
};
#endif
inline void ParallelFor(const int p_end, void (*p_func)(void *, uint32_t), void *p_userdata) {
	const int max_bg_tasks = godot::MAX(1, godot::OS::get_singleton()->get_processor_count() - 2);

	godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();

	const int64_t group_id = pool->add_native_group_task(
			p_func,
			p_userdata,
			p_end, // elements = p_end (calls p_func with p_y = p_end - 1)
			max_bg_tasks,
			false // low priority
	);

	pool->wait_for_group_task_completion(group_id);
}

} //namespace Helper

#endif //GODOT_CPP_TEMPLATE_HELPER_H