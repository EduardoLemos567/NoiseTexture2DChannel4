//
// Created by eduardo on 21/12/2026.
//
#include "build_image_data.h"

#include "apply_seamless.h"
#include "helper.h"
#include "noise_texture_2d_channel_4.h"

#include <cfloat>

namespace BuildImageData {
using namespace godot;

namespace {
template <bool IN_3D_SPACE>
_ALWAYS_INLINE_ void read_noise_normalized(const Noise *p_noise, const int p_width, const int p_y, [[maybe_unused]] const int p_z, float *p_dst, int64_t &r_idx, real_t &r_min, real_t &r_max) {
	for (int x = 0; x < p_width; x++) {
		float n;
		if constexpr (IN_3D_SPACE)
			n = p_noise->get_noise_3d(x, p_y, p_z);
		else
			n = p_noise->get_noise_2d(x, p_y);

		if (n > r_max)
			r_max = n;

		if (n < r_min)
			r_min = n;

		p_dst[r_idx++] = n;
	}
}

template <bool INVERT>
_ALWAYS_INLINE_ void write_noise_normalized(const int p_width, const float *p_src, [[maybe_unused]] const real_t p_max, [[maybe_unused]] const real_t p_min, int64_t &p_idx, uint8_t *p_dest, const float p_scale) {
	int i = 0;
	for (int x = 0; x < p_width; x++) {
		if constexpr (INVERT)
			p_dest[i++] = static_cast<uint8_t>(CLAMP((p_max - p_src[p_idx++]) * p_scale, 0.0f, 255.0f));
		else
			p_dest[i++] = static_cast<uint8_t>(CLAMP((p_src[p_idx++] - p_min) * p_scale, 0.0f, 255.0f));
	}
}

template <bool IN_3D_SPACE>
_ALWAYS_INLINE_ void read_noise_unnormalized(const Noise *p_noise, const int p_width, const int p_y, [[maybe_unused]] const int p_z, uint8_t *p_dst, const float multi, const float offset) {
	int i = 0;
	for (int x = 0; x < p_width; x++) {
		float flt;
		if constexpr (IN_3D_SPACE)
			flt = p_noise->get_noise_3d(x, p_y, p_z);
		else
			flt = p_noise->get_noise_2d(x, p_y);
		p_dst[i++] = static_cast<uint8_t>(CLAMP(flt * multi + offset, 0.0f, 255.0f));
	}
}

struct UnnormalizedNoiseTask {
	const Noise *noise_ptr;
	uint8_t *result_ptrw;
	const int width;
	const int z;
	const float multi;
	const bool in_3d_space;
	static void process_each(void *p_userdata, const uint32_t p_y) {
		const UnnormalizedNoiseTask *data = static_cast<UnnormalizedNoiseTask *>(p_userdata);
		const int64_t row_byte_size = data->width;
		uint8_t *row_dst = data->result_ptrw + static_cast<int64_t>(p_y) * row_byte_size;
		constexpr float offset = 127.5f;

		if (data->in_3d_space)
			read_noise_unnormalized<true>(data->noise_ptr, data->width, p_y, data->z, row_dst, data->multi, offset);
		else
			read_noise_unnormalized<false>(data->noise_ptr, data->width, p_y, 0, row_dst, data->multi, offset);
	}
};

struct NormalizedNoiseReadTask {
	const Noise *noise_ptr;
	float *result_ptrw;
	real_t *row_min_vals; // Flat [height]
	real_t *row_max_vals; // Flat [height]
	const int64_t slice_float_offset;
	const int width;
	const int z;
	const bool in_3d_space;
	static void process_each(void *p_userdata, const uint32_t p_y) {
		const NormalizedNoiseReadTask *data = static_cast<NormalizedNoiseReadTask *>(p_userdata);
		const int64_t row_stride = data->width;
		int64_t row_base_idx = data->slice_float_offset + static_cast<int64_t>(p_y) * row_stride;

		data->row_min_vals[p_y] = FLT_MAX;
		data->row_max_vals[p_y] = -FLT_MAX;

		if (data->in_3d_space)
			read_noise_normalized<true>(data->noise_ptr, data->width, p_y, data->z, data->result_ptrw, row_base_idx, data->row_min_vals[p_y], data->row_max_vals[p_y]);
		else
			read_noise_normalized<false>(data->noise_ptr, data->width, p_y, 0, data->result_ptrw, row_base_idx, data->row_min_vals[p_y], data->row_max_vals[p_y]);
	}
};

struct NormalizedNoiseWriteTask {
	const float *noise_values_ptr;
	uint8_t *result_ptrw;
	const real_t min_val;
	const real_t max_val;
	const float scale;
	const int64_t slice_float_offset;
	const int width;
	const bool invert;
	static void process_each(void *p_userdata, const uint32_t p_y) {
		const NormalizedNoiseWriteTask *data = static_cast<NormalizedNoiseWriteTask *>(p_userdata);
		const int64_t row_byte_size = data->width;
		const int64_t row_stride = row_byte_size;
		int64_t row_base_idx = data->slice_float_offset + static_cast<int64_t>(p_y) * row_stride;
		uint8_t *row_dst = data->result_ptrw + static_cast<int64_t>(p_y) * row_byte_size;

		if (data->invert)
			write_noise_normalized<true>(data->width, data->noise_values_ptr, data->max_val, 0, row_base_idx, row_dst, data->scale);
		else
			write_noise_normalized<false>(data->width, data->noise_values_ptr, 0, data->min_val, row_base_idx, row_dst, data->scale);
	}
};

Vector<PackedByteArray> build_image_data(const Ref<NoisePerChannel> &p_noise, const int p_width, const int p_height, const int p_depth, const bool p_in_3d_space) {
#if PROFILE_TIME
	Helper::ScopedTimer timer{ "build_image" };
#endif
	ERR_FAIL_COND_V(p_width <= 0 || p_height <= 0 || p_depth <= 0, Vector<PackedByteArray>());
	ERR_FAIL_COND_V(p_noise.is_null(), Vector<PackedByteArray>());

	Vector<PackedByteArray> result_arrays;
	result_arrays.resize(p_depth);

	const int64_t image_byte_size = p_width * p_height;
	const Noise *noise_ptr = p_noise->get_noise().ptr();
	const bool is_empty_channel = noise_ptr == nullptr;

	const bool is_inverted = p_noise->is_inverted();

	if (p_noise->is_normalized()) {
		// Layout matches loop order [z][y][c][x] -> 100% linear idx++ writes AND reads!
		PackedFloat32Array noise_values;
		if (!is_empty_channel)
			noise_values.resize(image_byte_size * p_depth);
		float *noise_values_ptrw = noise_values.ptrw();

		real_t min_val = FLT_MAX;
		real_t max_val = -FLT_MAX;

		// Pass 1: Read normalized noise per slice/row and track per-row min/max
		if (!is_empty_channel) {
			for (int z = 0; z < p_depth; z++) {
				// Per-row min/max buffers to avoid data races during ParallelFor
				Vector<real_t> row_min_vals;
				Vector<real_t> row_max_vals;
				row_min_vals.resize(p_height);
				row_max_vals.resize(p_height);

				NormalizedNoiseReadTask task_data = {
					p_noise->get_noise().ptr(),
					noise_values_ptrw,
					row_min_vals.ptrw(),
					row_max_vals.ptrw(),
					z * image_byte_size,
					p_width,
					z,
					p_in_3d_space,
				};

				Helper::TaskRunner task_runner{
					.group_task{
							&NormalizedNoiseReadTask::process_each,
							&task_data,
							static_cast<int32_t>(p_height) }
				};
				task_runner.run_wait_group_task();

				for (int y = 0; y < p_height; y++) {
					min_val = MIN(min_val, row_min_vals[y]);
					max_val = MAX(max_val, row_max_vals[y]);
				}
			}
		}

		// Precompute multiplication scale outside the loop
		float scale = 0.0f;
		if (const float range = max_val - min_val; !is_empty_channel && range > 0.0f) {
			scale = 255.0f / range;
		}

		// Pass 2: Write image data from saved noise in parallel per slice
		for (int z = 0; z < p_depth; z++) {
			PackedByteArray result_data;
			result_data.resize(image_byte_size);
			uint8_t *result_data_ptrw = result_data.ptrw();

			if (is_empty_channel)
				memset(result_data_ptrw, 0, image_byte_size);
			else {
				NormalizedNoiseWriteTask task_data = {
					noise_values_ptrw,
					result_data_ptrw,
					min_val,
					max_val,
					scale,
					z * image_byte_size,
					p_width,
					is_inverted,
				};

				Helper::TaskRunner task_runner{
					.group_task{
							&NormalizedNoiseWriteTask::process_each,
							&task_data,
							static_cast<int32_t>(p_height) }
				};
				task_runner.run_wait_group_task();
			}
			result_arrays.write[z] = result_data;
		}
	} else {
		// Without normalization: expected range is [-1, 1]
		const float multi = is_inverted ? -127.5f : 127.5f;

		for (int z = 0; z < p_depth; z++) {
			PackedByteArray result_data;
			result_data.resize(image_byte_size);
			uint8_t *result_data_ptrw = result_data.ptrw();

			if (is_empty_channel) {
				// If any channel is empty, we need to clear the buffer first
				memset(result_data_ptrw, 0, image_byte_size);
			} else {
				UnnormalizedNoiseTask task_data = {
					noise_ptr,
					result_data_ptrw, // Will be set per slice
					p_width,
					0, // Will be set per slice
					multi,
					p_in_3d_space,
				};

				Helper::TaskRunner task_runner{
					.group_task{
							&UnnormalizedNoiseTask::process_each,
							&task_data,
							static_cast<int32_t>(p_height) }
				};
				task_runner.run_wait_group_task();
			}

			result_arrays.write[z] = result_data;
		}
	}

	return result_arrays;
}

struct CombineChannelTask {
	const int num_channels;
	const int width;
	const int height;
	const int z;
	const Vector<PackedByteArray> *data_arrays;
	const int data_arrays_size;
	uint8_t *dest_data;
	const int dest_data_size;
	static void process_each(void *p_user_data, const uint32_t p_channel) {
		const CombineChannelTask *data = static_cast<CombineChannelTask *>(p_user_data);
		if (data->data_arrays[p_channel].is_empty()) {
			for (int y = 0; y < data->height; y++) {
				for (int x = 0; x < data->width; x++) {
					const int64_t pixel_idx = static_cast<int64_t>(y) * data->width + x;

					data->dest_data[pixel_idx * data->num_channels + p_channel] = 0;
				}
			}
		} else {
			const uint8_t *src_data = data->data_arrays[p_channel][data->z].ptr();
			for (int y = 0; y < data->height; y++) {
				for (int x = 0; x < data->width; x++) {
					const int64_t pixel_idx = static_cast<int64_t>(y) * data->width + x;

					data->dest_data[pixel_idx * data->num_channels + p_channel] = src_data[pixel_idx];
				}
			}
		}
	}
};
} //namespace

void BuildImageTask::process_each(void *p_user_data, const uint32_t p_channel) {
	const BuildImageTask *data = static_cast<BuildImageTask *>(p_user_data);

	const Ref<NoisePerChannel> per_channel = data->noises[p_channel];

	if (per_channel.is_null() || per_channel->get_noise().is_null())
		return;

	if (per_channel->is_seamless()) {
		const real_t seamless_blend_skirt = per_channel->get_seamless_blend_skirt();
		const int skirt_width = data->width * seamless_blend_skirt;
		const int skirt_height = data->height * seamless_blend_skirt;
		const int skirt_depth = data->depth * seamless_blend_skirt;

		const int src_width = data->width + skirt_width;
		const int src_height = data->height + skirt_height;
		const int src_depth = data->depth + skirt_depth;

		const Vector<PackedByteArray> temp_data = build_image_data(per_channel, src_width, src_height, src_depth, data->in_3d_space);
		data->result_arrays[p_channel] = ApplySeamless::apply(per_channel, temp_data, data->width, data->height, data->depth);
	} else
		data->result_arrays[p_channel] = build_image_data(per_channel, data->width, data->height, data->depth, data->in_3d_space);
}

Vector<Ref<Image>> combine_channels(const Vector<Vector<PackedByteArray>> &data_arrays, const int p_width, const int p_height, const int p_depth) {
#if PROFILE_TIME
	Helper::ScopedTimer timer{ "combine_channels" };
#endif
	const int num_channels = data_arrays.size();

	ERR_FAIL_COND_V(num_channels < 1 || num_channels > 4, Vector<Ref<Image>>());
	ERR_FAIL_COND_V(p_width <= 0 || p_height <= 0 || p_depth <= 0, Vector<Ref<Image>>());

	for (int c = 0; c < num_channels; c++) {
		if (data_arrays[c].is_empty())
			continue;
		ERR_FAIL_COND_V(data_arrays[c].size() < p_depth, Vector<Ref<Image>>());
		for (int z = 0; z < p_depth; z++)
			ERR_FAIL_COND_V(data_arrays[c][z].size() < static_cast<int64_t>(p_width) * p_height, Vector<Ref<Image>>());
	}

	const Image::Format format = NoiseTexture2DChannel4::expected_format(num_channels);
	Vector<Ref<Image>> images;
	images.resize(p_depth);

	for (int z = 0; z < p_depth; z++) {
		PackedByteArray image_data;
		image_data.resize(p_width * p_height * num_channels);

		CombineChannelTask task_data = {
			num_channels,
			p_width,
			p_height,
			z,
			data_arrays.ptr(),
			static_cast<int32_t>(data_arrays.size()),
			image_data.ptrw(),
			static_cast<int32_t>(image_data.size())
		};

		Helper::TaskRunner task_runner{
			.group_task{
					&CombineChannelTask::process_each,
					&task_data,
					static_cast<int32_t>(num_channels) }
		};
		task_runner.run_wait_group_task();

		images.write[z] = Image::create_from_data(p_width, p_height, false, format, image_data);
	}

	return images;
}
} //namespace BuildImageData
