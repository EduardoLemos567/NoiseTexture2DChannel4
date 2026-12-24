//
// Created by eduardo on 21/12/2026.
//

#include "apply_seamless.h"
#include "helper.h"

namespace ApplySeamless {

using namespace godot;

namespace {

class ImageBuffer {
	uint8_t *img;
	int width;
	int height;
	int offset_x;
	int offset_y;
	int alt_width;
	int alt_height;

public:
	enum ALT_MODULO {
		ALT_XY,
		ALT_X,
		ALT_Y,
		DEFAULT,
	};

	ImageBuffer(
			uint8_t *const img, const int width, const int height,
			const int offset_x = 0, const int offset_y = 0,
			const int alt_width = 0, const int alt_height = 0) : img(img),
																 width(width),
																 height(height),
																 offset_x(offset_x),
																 offset_y(offset_y),
																 alt_width(alt_width),
																 alt_height(alt_height) {}

private:
	int calc_offset(const int x, const int y, const ALT_MODULO mode) const {
		switch (mode) {
			case ALT_XY:
				return (x + offset_x) % alt_width + ((y + offset_y) % alt_height) * width;
			case ALT_X:
				return (x + offset_x) % alt_width + ((y + offset_y) % height) * width;
			case ALT_Y:
				return (x + offset_x) % width + ((y + offset_y) % alt_height) * width;
			default:
				return (x + offset_x) % width + ((y + offset_y) % height) * width;
		}
	}

public:
	_ALWAYS_INLINE_ uint8_t &operator()(const int x, const int y, const ALT_MODULO mode = DEFAULT) const {
		return img[calc_offset(x, y, mode)];
	}
};

_ALWAYS_INLINE_ uint8_t alpha_blend(const uint8_t p_bg, const uint8_t p_fg, const uint8_t p_alpha) {
	const int16_t alpha = static_cast<int16_t>(p_alpha) + (p_alpha >> 7);
	const int16_t fg16 = p_fg;
	const int16_t bg16 = p_bg;

	return static_cast<uint8_t>(bg16 + ((alpha * (fg16 - bg16)) >> 8));
}

_ALWAYS_INLINE_ int calculate_alpha(const int a, const int half, const int skirt) {
	return 255 *
			(1 - Math::smoothstep(0.1f, 0.9f, static_cast<float>(a - half) / static_cast<float>(skirt)));
}

struct SwizzleQ14Task {
	const ImageBuffer src_reader;
	const ImageBuffer dest_writer;
	const int width;
	static void process_each(void *p_userdata, const uint32_t p_y) {
		const SwizzleQ14Task *data = static_cast<SwizzleQ14Task *>(p_userdata);
		for (int x = 0; x < data->width; x++) {
			// src_reader has a half offset and the shorter modulo ignores the skirt.
			// It reads and writes in Q1-4 order (see map above), skipping the
			// skirt.
			data->dest_writer(x, p_y) = data->src_reader(x, p_y, ImageBuffer::ALT_XY);
		}
	}
};

struct BlendVerticalTask {
	const ImageBuffer src_reader;
	const ImageBuffer dest_reader;
	const ImageBuffer dest_writer;
	const int height;
	const int half_width;
	const int half_height;
	const int skirt_edge_x;
	const int skirt_edge_y;
	const int skirt_width;
	int repeats() const {
		return skirt_edge_x - half_width;
	}
	static void process_each(void *p_userdata, const uint32_t p_i) {
		const BlendVerticalTask *data = static_cast<BlendVerticalTask *>(p_userdata);
		const int x = data->half_width + p_i;
		const int alpha = calculate_alpha(x, data->half_width, data->skirt_width);
		for (int y = 0; y < data->height; y++) {
			// Skip the center square
			if (y == data->half_height) {
				y = data->skirt_edge_y - 1;
			} else {
				// Starts reading at s2, ALT_Y skips s3, and continues with s1.
				const uint8_t bg = data->dest_reader(x, y);
				const uint8_t fg = data->src_reader(x, y, ImageBuffer::ALT_Y);
				data->dest_writer(x, y) = alpha_blend(bg, fg, alpha);
			}
		}
	}
};

struct BlendHorizontalTask {
	const ImageBuffer src_reader;
	const ImageBuffer dest_reader;
	const ImageBuffer dest_writer;
	const int width;
	const int half_width;
	const int half_height;
	const int skirt_edge_x;
	const int skirt_edge_y;
	const int skirt_height;
	int repeats() const {
		return skirt_edge_y - half_height;
	}
	static void process_each(void *p_userdata, const uint32_t p_i) {
		const BlendHorizontalTask *data = static_cast<BlendHorizontalTask *>(p_userdata);
		const int y = data->half_height + p_i;
		const int alpha = calculate_alpha(y, data->half_height, data->skirt_height);
		for (int x = 0; x < data->width; x++) {
			// Skip the center square
			if (x == data->half_width) {
				x = data->skirt_edge_x - 1;
			} else {
				// Starts reading at s4, skips s3, continues with s5.
				const uint8_t bg = data->dest_reader(x, y);
				const uint8_t fg = data->src_reader(x, y, ImageBuffer::ALT_X);
				data->dest_writer(x, y) = alpha_blend(bg, fg, alpha);
			}
		}
	}
};

struct BlendSquareTask {
	const ImageBuffer src_reader;
	const ImageBuffer dest_writer;
	const int half_width;
	const int half_height;
	const int skirt_edge_x;
	const int skirt_edge_y;
	const int skirt_width;
	const int skirt_height;
	int repeats() const {
		return skirt_edge_y - half_height;
	}
	static void process_each(void *p_userdata, const uint32_t p_i) {
		const BlendSquareTask *data = static_cast<BlendSquareTask *>(p_userdata);
		const int y = data->half_height + p_i;
		for (int x = data->half_width; x < data->skirt_edge_x; x++) {
			const int xpos = calculate_alpha(x, data->half_width, data->skirt_width);
			const int ypos = calculate_alpha(y, data->half_height, data->skirt_height);

			// Blend s3(Q1) onto s5(Q2) for the top half.
			const uint8_t tp_bg = data->src_reader(x, y, ImageBuffer::ALT_X);
			const uint8_t tp_fg = data->src_reader(x, y);
			const uint8_t tp_bl = alpha_blend(tp_bg, tp_fg, xpos);
			// Blend s1(Q3) onto Q4 for the bottom half.
			const uint8_t bt_bg = data->src_reader(x, y, ImageBuffer::ALT_XY);
			const uint8_t bt_fg = data->src_reader(x, y, ImageBuffer::ALT_Y);
			const uint8_t bt_bl = alpha_blend(bt_bg, bt_fg, xpos);
			// Blend the top half onto the bottom half.
			data->dest_writer(x, y) = alpha_blend(bt_bl, tp_bl, ypos);
		}
	}
};
} //namespace

Vector<PackedByteArray> apply(const Ref<NoisePerChannel> &p_noise, const Vector<PackedByteArray> &p_src, const int p_width, const int p_height, const int p_depth) {
	/*
	To make a seamless image, we swap the quadrants so the edges are perfect matches.
	We initially get a 10% larger image so we have an overlap we can use to blend over the seams.

	Noise::img_buff::operator() acts as a multi-dimensional array indexer.
	It does the array math, translates between the flipped and non-flipped quadrants, and manages offsets and modulos.

	Here is how the larger source image and final output image map to each other:

	Output size = p_width*p_height	Source w/ extra 10% skirt `s` size = src_width*src_height
	Q1   Q2							Q4	Q3 s1
	Q3   Q4							Q2	Q1 s2
									s5	s4 s3

	All of the loops use output coordinates, so Output:Q1 == Source:Q1
	Ex: Output(half_width, half_height) [the midpoint, corner of Q1/Q4] =>
	on Source it's translated to
	corner of Q1/s3 unless the ALT_XY modulo moves it to Q4
	*/
#if PROFILE_TIME
	Helper::ScopedTimer timer{ "apply_seamless_single" };
#endif

	const real_t blend_skirt = p_noise->get_seamless_blend_skirt();

	ERR_FAIL_COND_V(blend_skirt < 0, Vector<PackedByteArray>());
	ERR_FAIL_COND_V(p_src.is_empty() || p_src[0].is_empty(), Vector<PackedByteArray>());
	ERR_FAIL_COND_V(p_width <= 0 || p_height <= 0 || p_depth <= 0, Vector<PackedByteArray>());

	const int skirt_width = MAX(1, p_width * blend_skirt);
	const int skirt_height = MAX(1, p_height * blend_skirt);
	const int src_width = p_width + skirt_width;
	const int src_height = p_height + skirt_height;
	const int src_depth = p_src.size();
	const int required_depth = p_depth > 1 ? p_depth + MAX(1, p_depth * blend_skirt) : p_depth;
	ERR_FAIL_COND_V(src_depth < required_depth, Vector<PackedByteArray>());
	for (int z = 0; z < src_depth; z++)
		ERR_FAIL_COND_V(p_src[z].size() != static_cast<int64_t>(src_width) * src_height, Vector<PackedByteArray>());
	const int half_width = p_width * 0.5;
	const int half_height = p_height * 0.5;
	const int skirt_edge_x = MIN(p_width, half_width + skirt_width);
	const int skirt_edge_y = MIN(p_height, half_height + skirt_height);

	Vector<PackedByteArray> result_arrays;
	result_arrays.resize(src_depth);

	//  First blend across x and y for all slices.
	for (int z = 0; z < src_depth; z++) {
		const PackedByteArray src_data = p_src[z];
		PackedByteArray dest_data;
		dest_data.resize(p_width * p_height);
		{
			const ImageBuffer src_reader = {
				const_cast<uint8_t *>(src_data.ptr()),
				src_width,
				src_height,
				half_width,
				half_height,
				p_width,
				p_height,
			};

			// `dest_writer` is setup for straight x/y coordinate array access.
			const ImageBuffer dest_writer = {
				dest_data.ptrw(),
				p_width,
				p_height,
			};
			// `dest_reader` is a readable pointer to `dest_writer`, i.e. what has already been
			// written to the output buffer.
			const ImageBuffer dest_reader = {
				const_cast<uint8_t *>(dest_data.ptr()),
				p_width,
				p_height,
			};

			{
				// Swap the quadrants to make edges seamless.
				SwizzleQ14Task task_data = {
					src_reader,
					dest_writer,
					p_width,
				};

				Helper::TaskRunner task_runner{
					.group_task{
							&SwizzleQ14Task::process_each,
							&task_data,
							static_cast<int32_t>(p_height) }
				};
				task_runner.run_wait_group_task();
			}
			{
				// Blend the vertical skirt over the middle seam.
				BlendVerticalTask task_data = {
					src_reader,
					dest_reader,
					dest_writer,
					p_height,
					half_width,
					half_height,
					skirt_edge_x,
					skirt_edge_y,
					skirt_width,
				};
				Helper::TaskRunner task_runner{
					.group_task{
							&BlendVerticalTask::process_each,
							&task_data,
							task_data.repeats() }
				};
				task_runner.run_wait_group_task();
			}
			{
				// Blend the horizontal skirt over the middle seam.
				BlendHorizontalTask task_data = {
					src_reader,
					dest_reader,
					dest_writer,
					p_width,
					half_width,
					half_height,
					skirt_edge_x,
					skirt_edge_y,
					skirt_height,
				};
				Helper::TaskRunner task_runner{
					.group_task{
							&BlendHorizontalTask::process_each,
							&task_data,
							task_data.repeats() }
				};
				task_runner.run_wait_group_task();
			}
			{
				// Fill in the center square. dest_writer starts at the top left of Q4, which is the
				// equivalent of the top left of s3, unless a modulo is used.
				BlendSquareTask task_data = {
					src_reader,
					dest_writer,
					half_width,
					half_height,
					skirt_edge_x,
					skirt_edge_y,
					skirt_width,
					skirt_height,
				};
				Helper::TaskRunner task_runner{
					.group_task{
							&BlendSquareTask::process_each,
							&task_data,
							task_data.repeats() }
				};
				task_runner.run_wait_group_task();
			}
		}

		result_arrays.write[z] = dest_data;
	}

	// Now blend across z.
	if (p_depth > 1) {
		const int skirt_depth = MAX(1, p_depth * blend_skirt);
		const int half_depth = p_depth * 0.5;
		const int skirt_edge_z = half_depth + skirt_depth;

		// Swap halves on depth.
		for (int i = 0; i < half_depth; i++) {
			const PackedByteArray img = result_arrays[i];
			result_arrays.write[i] = result_arrays[i + half_depth];
			result_arrays.write[i + half_depth] = img;
		}

		Vector<PackedByteArray> data_arrays_with_depth = result_arrays;
		data_arrays_with_depth.resize(p_depth);

		// Scale seamless generation to third dimension.
		for (int z = half_depth; z < skirt_edge_z; z++) {
			const int alpha = calculate_alpha(z, half_depth, skirt_depth);

			const PackedByteArray img = result_arrays[z % p_depth];
			const PackedByteArray skirt = result_arrays[z - half_depth + p_depth];

			PackedByteArray dest_data;
			dest_data.resize(result_arrays[0].size());

			for (int i = 0; i < img.size(); i++) {
				dest_data[i] = alpha_blend(img[i], skirt[i], alpha);
			}

			data_arrays_with_depth.write[z % p_depth] = dest_data;
		}
		return data_arrays_with_depth;
	}
	return result_arrays;
}
} //namespace ApplySeamless