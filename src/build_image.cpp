//
// Created by eduardo on 21/12/2026.
//
#include "build_image.h"
#include "helper.h"
#include "noise_texture_2d_channel_4.h"

#include <cfloat>

namespace BuildImage {
using namespace godot;

namespace {
template <bool IN_3D_SPACE>
_ALWAYS_INLINE_ void read_noise_normalized(const Noise *p_noise, const int p_width, const int p_y, [[maybe_unused]] const int p_z, float *p_dst, int64_t &r_idx, real_t &r_min, real_t &r_max) {
	for (int x = 0; x < p_width; x++) {
		float n;
		if constexpr (IN_3D_SPACE) {
			n = p_noise->get_noise_3d(x, p_y, p_z);
		} else {
			n = p_noise->get_noise_2d(x, p_y);
		}

		if (n > r_max) {
			r_max = n;
		}
		if (n < r_min) {
			r_min = n;
		}
		p_dst[r_idx++] = n;
	}
}

template <bool INVERT>
_ALWAYS_INLINE_ void write_noise_normalized(const int p_width, const int p_noise_channels, const float *p_src, [[maybe_unused]] const real_t p_max, [[maybe_unused]] const real_t p_min, int64_t &p_idx, uint8_t *p_dest, const float p_scale, int64_t &p_dst_idx) {
	for (int x = 0; x < p_width; x++) {
		if constexpr (INVERT) {
			p_dest[p_dst_idx] = static_cast<uint8_t>(CLAMP((p_max - p_src[p_idx++]) * p_scale, 0.0f, 255.0f));
		} else {
			p_dest[p_dst_idx] = static_cast<uint8_t>(CLAMP((p_src[p_idx++] - p_min) * p_scale, 0.0f, 255.0f));
		}
		p_dst_idx += p_noise_channels;
	}
}

template <bool IN_3D_SPACE>
_ALWAYS_INLINE_ void read_noise_unnormalized(const Noise *p_noise, const int p_noise_channels, const int p_width, const int p_y, [[maybe_unused]] const int p_z, uint8_t *p_dst, int64_t &dst_idx, const float multi, const float offset) {
	for (int x = 0; x < p_width; x++) {
		float flt;
		if constexpr (IN_3D_SPACE) {
			flt = p_noise->get_noise_3d(x, p_y, p_z);
		} else {
			flt = p_noise->get_noise_2d(x, p_y);
		}
		p_dst[dst_idx] = static_cast<uint8_t>(CLAMP(flt * multi + offset, 0.0f, 255.0f));
		dst_idx += p_noise_channels;
	}
}

struct UnnormalizedNoiseTask {
	Noise *const *noise_ptr;
	uint8_t *result_data_ptrw;
	const int width;
	const int noise_channels;
	const int z;
	const float multi;
	const bool in_3d_space;
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_y) {
		const UnnormalizedNoiseTask *data = static_cast<const UnnormalizedNoiseTask *>(p_userdata);
		const int64_t row_byte_size = static_cast<int64_t>(data->width) * data->noise_channels;
		uint8_t *row_dst = data->result_data_ptrw + (static_cast<int64_t>(p_y) * row_byte_size);
		for (int c = 0; c < data->noise_channels; c++) {
			constexpr float offset = 127.5f;
			const Noise *noise = data->noise_ptr[c];

			if (!noise) {
				continue;
			}

			int64_t dst_idx = c;

			if (data->in_3d_space) {
				read_noise_unnormalized<true>(noise, data->noise_channels, data->width, p_y, data->z, row_dst, dst_idx, data->multi, offset);
			} else {
				read_noise_unnormalized<false>(noise, data->noise_channels, data->width, p_y, 0, row_dst, dst_idx, data->multi, offset);
			}
		}
	}
};

struct NormalizedNoiseReadTask {
	Noise *const *noise_ptr;
	float *noise_values_ptrw;
	real_t *row_min_vals; // Flat [height * MAX_CHANNELS]
	real_t *row_max_vals; // Flat [height * MAX_CHANNELS]
	const int64_t slice_float_offset;
	const int width;
	const int noise_channels;
	const int z;
	const bool in_3d_space;
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_y) {
		const NormalizedNoiseReadTask *data = static_cast<const NormalizedNoiseReadTask *>(p_userdata);
		const int64_t row_stride = static_cast<int64_t>(data->noise_channels) * data->width;
		const int64_t row_base_idx = data->slice_float_offset + (static_cast<int64_t>(p_y) * row_stride);

		real_t *row_min = data->row_min_vals + (static_cast<int64_t>(p_y) * NoiseTexture2DChannel4::MAX_CHANNELS);
		real_t *row_max = data->row_max_vals + (static_cast<int64_t>(p_y) * NoiseTexture2DChannel4::MAX_CHANNELS);

		for (int c = 0; c < data->noise_channels; c++) {
			const Noise *noise = data->noise_ptr[c];
			int64_t idx = row_base_idx + (static_cast<int64_t>(c) * data->width);

			if (!noise) {
				row_min[c] = FLT_MAX;
				row_max[c] = -FLT_MAX;
				continue;
			}

			real_t min_v = FLT_MAX;
			real_t max_v = -FLT_MAX;

			if (data->in_3d_space) {
				read_noise_normalized<true>(noise, data->width, p_y, data->z, data->noise_values_ptrw, idx, min_v, max_v);
			} else {
				read_noise_normalized<false>(noise, data->width, p_y, 0, data->noise_values_ptrw, idx, min_v, max_v);
			}

			row_min[c] = min_v;
			row_max[c] = max_v;
		}
	}
};

struct NormalizedNoiseWriteTask {
	const float *noise_values_ptr;
	uint8_t *result_data_ptrw;
	const real_t *min_vals;
	const real_t *max_vals;
	const float *scale;
	const int64_t slice_float_offset;
	const int width;
	const int noise_channels;
	const bool invert;
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_y) {
		const NormalizedNoiseWriteTask *data = static_cast<const NormalizedNoiseWriteTask *>(p_userdata);
		const int64_t row_byte_size = static_cast<int64_t>(data->width) * data->noise_channels;
		const int64_t row_stride = row_byte_size;
		const int64_t row_base_idx = data->slice_float_offset + (static_cast<int64_t>(p_y) * row_stride);
		uint8_t *row_dst = data->result_data_ptrw + (static_cast<int64_t>(p_y) * row_byte_size);

		for (int c = 0; c < data->noise_channels; c++) {
			const float s = data->scale[c];
			if (s == 0.0f) {
				continue;
			}

			int64_t src_idx = row_base_idx + static_cast<int64_t>(c) * data->width;
			int64_t dst_idx = c;

			if (data->invert) {
				write_noise_normalized<true>(data->width, data->noise_channels, data->noise_values_ptr, data->max_vals[c], 0, src_idx, row_dst, s, dst_idx);
			} else {
				write_noise_normalized<false>(data->width, data->noise_channels, data->noise_values_ptr, 0, data->min_vals[c], src_idx, row_dst, s, dst_idx);
			}
		}
	}
};

} //namespace

Vector<Ref<Image>> run(TypedArray<Noise> p_noises, const int p_width, const int p_height, const int p_depth, const bool p_invert, const bool p_in_3d_space, const bool p_normalize) {
#if PROFILE_TIME
	Helper::ScopedTimer timer{ "build_image" };
#endif
	ERR_FAIL_COND_V(p_width <= 0 || p_height <= 0 || p_depth <= 0, Vector<Ref<Image>>());
	VALIDATE_NOISES_SIZE(p_noises, Vector<Ref<Image>>());

	Vector<Ref<Image>> result_images;
	result_images.resize(p_depth);

	const int noise_channels = p_noises.size();
	const int64_t row_byte_size = static_cast<int64_t>(p_width) * noise_channels;
	const int64_t slice_byte_size = row_byte_size * p_height;
	const Image::Format format = NoiseTexture2DChannel4::expected_format(noise_channels);

	Noise *noise_ptr[NoiseTexture2DChannel4::MAX_CHANNELS] = { nullptr };
	bool has_empty_channel = false;
	for (int c = 0; c < noise_channels; c++) {
		if (const Ref<Noise> n = p_noises[c]; n.is_valid()) {
			noise_ptr[c] = n.ptr();
		} else {
			has_empty_channel = true;
		}
	}

	if (p_normalize) {
		// Layout matches loop order [z][y][c][x] -> 100% linear idx++ writes AND reads!
		const int64_t slice_float_count = slice_byte_size;
		PackedFloat32Array noise_values;
		noise_values.resize(slice_float_count * p_depth);
		float *noise_values_ptrw = noise_values.ptrw();

		// Per-row min/max buffers to avoid data races during ParallelFor
		Vector<real_t> row_min_vals;
		Vector<real_t> row_max_vals;
		row_min_vals.resize(static_cast<int64_t>(p_height) * NoiseTexture2DChannel4::MAX_CHANNELS);
		row_max_vals.resize(static_cast<int64_t>(p_height) * NoiseTexture2DChannel4::MAX_CHANNELS);

		real_t min_vals[NoiseTexture2DChannel4::MAX_CHANNELS];
		real_t max_vals[NoiseTexture2DChannel4::MAX_CHANNELS];
		for (int c = 0; c < noise_channels; c++) {
			min_vals[c] = FLT_MAX;
			max_vals[c] = -FLT_MAX;
		}

		// Pass 1: Read normalized noise per slice/row and track per-row min/max
		for (int z = 0; z < p_depth; z++) {
			NormalizedNoiseReadTask read_task = {
				noise_ptr,
				noise_values_ptrw,
				row_min_vals.ptrw(),
				row_max_vals.ptrw(),
				z * slice_float_count,
				p_width,
				noise_channels,
				z,
				p_in_3d_space,
			};

			Helper::ParallelFor(p_height, &NormalizedNoiseReadTask::process, &read_task);

			for (int y = 0; y < p_height; y++) {
				const int64_t row_offset = static_cast<int64_t>(y) * NoiseTexture2DChannel4::MAX_CHANNELS;
				for (int c = 0; c < noise_channels; c++) {
					if (noise_ptr[c]) {
						min_vals[c] = MIN(min_vals[c], row_min_vals[row_offset + c]);
						max_vals[c] = MAX(max_vals[c], row_max_vals[row_offset + c]);
					}
				}
			}
		}

		// Precompute multiplication scale outside the loop
		float scale[NoiseTexture2DChannel4::MAX_CHANNELS] = { 0.0f };
		for (int c = 0; c < noise_channels; c++) {
			if (const float range = max_vals[c] - min_vals[c]; noise_ptr[c] && range > 0.0f) {
				scale[c] = 255.0f / range;
			}
		}

		// Pass 2: Write image data from saved noise in parallel per slice
		for (int z = 0; z < p_depth; z++) {
			PackedByteArray result_data;
			result_data.resize(slice_byte_size);
			uint8_t *result_data_ptrw = result_data.ptrw();

			if (has_empty_channel) {
				memset(result_data_ptrw, 0, slice_byte_size);
			}

			NormalizedNoiseWriteTask write_task = {
				noise_values_ptrw,
				result_data_ptrw,
				min_vals,
				max_vals,
				scale,
				z * slice_float_count,
				p_width,
				noise_channels,
				p_invert,
			};

			Helper::ParallelFor(p_height, &NormalizedNoiseWriteTask::process, &write_task);

			const Ref<Image> img = Image::create_from_data(p_width, p_height, false, format, result_data);
			result_images.write[z] = img;
		}
	} else {
		// Without normalization: expected range is [-1, 1]
		const float multi = p_invert ? -127.5f : 127.5f;

		for (int z = 0; z < p_depth; z++) {
			PackedByteArray result_data;
			result_data.resize(slice_byte_size);
			uint8_t *result_data_ptrw = result_data.ptrw();

			UnnormalizedNoiseTask task_data = {
				noise_ptr,
				result_data_ptrw, // Will be set per slice
				p_width,
				noise_channels,
				0, // Will be set per slice
				multi,
				p_in_3d_space,
			};

			if (has_empty_channel) {
				// If any channel is empty, we need to clear the buffer first
				memset(result_data_ptrw, 0, slice_byte_size);
			}

			Helper::ParallelFor(p_height, &UnnormalizedNoiseTask::process, &task_data);

			const Ref<Image> img = Image::create_from_data(p_width, p_height, false, format, result_data);
			result_images.write[z] = img;
		}
	}

	return result_images;
}
} //namespace BuildImage
