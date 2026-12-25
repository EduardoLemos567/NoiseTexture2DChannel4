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

struct TaskRunner {
	using NativeTaskFunc = void (*)(void *);
	using GroupTaskFunc = void (*)(void *, uint32_t);

	struct NativeTask {
		NativeTaskFunc func = nullptr;
		void *user_data = nullptr;
		godot::WorkerThreadPool::TaskID id = godot::WorkerThreadPool::INVALID_TASK_ID;
	};

	struct GroupTask {
		GroupTaskFunc func = nullptr;
		void *user_data = nullptr;
		int32_t group_size = 0;
		godot::WorkerThreadPool::GroupID id = godot::WorkerThreadPool::INVALID_TASK_ID;
	};

	GroupTask group_task;
	godot::Vector<NativeTask> native_tasks;

	void run_wait_group_task() {
		godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
		const int max_allowed_tasks = godot::MAX(1, godot::OS::get_singleton()->get_processor_count() - 2);

		group_task.id = pool->add_native_group_task(
				group_task.func,
				group_task.user_data,
				group_task.group_size,
				-1,
				false // low priority
		);

		pool->wait_for_group_task_completion(group_task.id);
	}

	void run_all_native_tasks() {
		godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();

		for (NativeTask &task : native_tasks) {
			if (task.id == godot::WorkerThreadPool::INVALID_TASK_ID)
				task.id = pool->add_native_task(task.func, task.user_data, false);
		}
	}

	void run_last_native_task() {
		godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();

		if (!native_tasks.is_empty()) {
			NativeTask &task = native_tasks.write[native_tasks.size() - 1];
			if (task.id == godot::WorkerThreadPool::INVALID_TASK_ID)
				task.id = pool->add_native_task(task.func, task.user_data, false);
		}
	}

	void wait_all_native_tasks() {
		godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
		for (NativeTask &task : native_tasks) {
			if (task.id != godot::WorkerThreadPool::INVALID_TASK_ID) {
				pool->wait_for_task_completion(task.id);
				task.id = godot::WorkerThreadPool::INVALID_TASK_ID;
			}
		}
	}
};

} //namespace Helper

#endif //GODOT_CPP_TEMPLATE_HELPER_H