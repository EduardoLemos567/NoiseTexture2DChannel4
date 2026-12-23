//
// Created by eduardo on 21/12/2026.
//

#include "apply_seamless.h"
#include "helper.h"

namespace ApplySeamless {

using namespace godot;

namespace {
#ifdef __clang__
using Pixel = uint8_t __attribute__((ext_vector_type(4)));
using Pixel16s = int16_t __attribute__((ext_vector_type(4))); // Note: element count (4), not byte size (8)
#else
using Pixel = uint8_t __attribute__((vector_size(4)));
using Pixel16s = int16_t __attribute__((vector_size(8)));
#endif

template <typename DestVec, typename SrcVec>
DestVec simd_convert(SrcVec src) {
#ifdef __CLION_IDE__
	return DestVec{};
#else
	return __builtin_convertvector(src, DestVec);
#endif
}

class ImageBuffer {
	uint8_t *img;
	int width;
	int height;
	int pixel_size;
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
			const int pixel_size, const int offset_x = 0, const int offset_y = 0,
			const int alt_width = 0, const int alt_height = 0) : img(img),
																 width(width),
																 height(height),
																 pixel_size(pixel_size),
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
	_ALWAYS_INLINE_ Pixel get_pixel(const int x, const int y, const ALT_MODULO mode = DEFAULT) const {
		Pixel r;

		const int offset = calc_offset(x, y, mode);
		if (pixel_size == 1)
			r = img[offset];
		else
			memcpy(&r, img + offset * pixel_size, pixel_size);

		return r;
	}
	_ALWAYS_INLINE_ void set_pixel(const int x, const int y, const Pixel &p_val, const ALT_MODULO mode = DEFAULT) const {
		const int offset = calc_offset(x, y, mode);
		if (pixel_size == 1)
			img[offset] = p_val[0];
		else
			memcpy(img + offset * pixel_size, &p_val, pixel_size);
	}
};

_ALWAYS_INLINE_ Pixel alpha_blend(const Pixel p_bg, const Pixel p_fg, const uint8_t p_alpha) {
	const int16_t alpha = static_cast<int16_t>(p_alpha) + (p_alpha >> 7);

	const Pixel16s fg16 = simd_convert<Pixel16s>(p_fg);
	const Pixel16s bg16 = simd_convert<Pixel16s>(p_bg);

	const Pixel16s blended = bg16 + ((alpha * (fg16 - bg16)) >> 8);

	return simd_convert<Pixel>(blended);
}
int get_format_pixel_size(const Image::Format format) {
	switch (format) {
		case Image::FORMAT_L8:
			return 1;
		case Image::FORMAT_RG8:
			return 2;
		case Image::FORMAT_RGB8:
			return 3;
		case Image::FORMAT_RGBA8:
			return 4;
		default:
			ERR_FAIL_V_EDMSG(-1,
					"Format not supported for noise texture.");
	}
}

_ALWAYS_INLINE_ int calculate_alpha(const int a, const int half, const int skirt) {
	return 255 *
			(1 - Math::smoothstep(0.1f, 0.9f, static_cast<float>(a - half) / static_cast<float>(skirt)));
}

struct SwizzleQ14Task {
	const ImageBuffer src_reader;
	const ImageBuffer dest_writer;
	const int width;
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_y) {
		const SwizzleQ14Task *data = static_cast<const SwizzleQ14Task *>(p_userdata);
		for (int x = 0; x < data->width; x++) {
			// src_reader has a half offset and the shorter modulo ignores the skirt.
			// It reads and writes in Q1-4 order (see map above), skipping the
			// skirt.
			const Pixel pixel = data->src_reader.get_pixel(x, p_y, ImageBuffer::ALT_XY);
			data->dest_writer.set_pixel(x, p_y, pixel);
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
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_i) {
		const BlendVerticalTask *data = static_cast<const BlendVerticalTask *>(p_userdata);
		const int x = data->half_width + p_i;
		const int alpha = calculate_alpha(x, data->half_width, data->skirt_width);
		for (int y = 0; y < data->height; y++) {
			// Skip the center square
			if (y == data->half_height) {
				y = data->skirt_edge_y - 1;
			} else {
				// Starts reading at s2, ALT_Y skips s3, and continues with s1.
				const Pixel bg = data->dest_reader.get_pixel(x, y);
				const Pixel fg = data->src_reader.get_pixel(x, y, ImageBuffer::ALT_Y);
				const Pixel bl = alpha_blend(bg, fg, alpha);
				data->dest_writer.set_pixel(x, y, bl);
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
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_i) {
		const BlendHorizontalTask *data = static_cast<const BlendHorizontalTask *>(p_userdata);
		const int y = data->half_height + p_i;
		const int alpha = calculate_alpha(y, data->half_height, data->skirt_height);
		for (int x = 0; x < data->width; x++) {
			// Skip the center square
			if (x == data->half_width) {
				x = data->skirt_edge_x - 1;
			} else {
				// Starts reading at s4, skips s3, continues with s5.
				const Pixel bg = data->dest_reader.get_pixel(x, y);
				const Pixel fg = data->src_reader.get_pixel(x, y, ImageBuffer::ALT_X);
				const Pixel bl = alpha_blend(bg, fg, alpha);
				data->dest_writer.set_pixel(x, y, bl);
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
	// ReSharper disable once CppParameterMayBeConstPtrOrRef
	static void process(void *p_userdata, const uint32_t p_i) {
		const BlendSquareTask *data = static_cast<const BlendSquareTask *>(p_userdata);
		const int y = data->half_height + p_i;
		for (int x = data->half_width; x < data->skirt_edge_x; x++) {
			const int xpos = calculate_alpha(x, data->half_width, data->skirt_width);
			const int ypos = calculate_alpha(y, data->half_height, data->skirt_height);

			// Blend s3(Q1) onto s5(Q2) for the top half.
			const Pixel tp_bg = data->src_reader.get_pixel(x, y, ImageBuffer::ALT_X);
			const Pixel tp_fg = data->src_reader.get_pixel(x, y);
			const Pixel tp_bl = alpha_blend(tp_bg, tp_fg, xpos);
			// Blend s1(Q3) onto Q4 for the bottom half.
			const Pixel bt_bg = data->src_reader.get_pixel(x, y, ImageBuffer::ALT_XY);
			const Pixel bt_fg = data->src_reader.get_pixel(x, y, ImageBuffer::ALT_Y);
			const Pixel bt_bl = alpha_blend(bt_bg, bt_fg, xpos);
			// Blend the top half onto the bottom half.
			const Pixel bl = alpha_blend(bt_bl, tp_bl, ypos);
			data->dest_writer.set_pixel(x, y, bl);
		}
	}
};
} //namespace
Vector<Ref<Image>> run(const Vector<Ref<Image>> &p_src, const int p_width, const int p_height, const int p_depth, const real_t p_blend_skirt) {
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
	Helper::ScopedTimer timer{ "apply_seamless" };
#endif
	ERR_FAIL_COND_V(p_blend_skirt < 0, Vector<Ref<Image>>());
	ERR_FAIL_COND_V(p_src.is_empty() || !p_src[0].is_valid(), Vector<Ref<Image>>());

	const int skirt_width = MAX(1, p_width * p_blend_skirt);
	const int skirt_height = MAX(1, p_height * p_blend_skirt);
	const int src_width = p_width + skirt_width;
	const int src_height = p_height + skirt_height;
	const int src_depth = p_src.size();
	const int half_width = p_width * 0.5;
	const int half_height = p_height * 0.5;
	const int skirt_edge_x = MIN(p_width, half_width + skirt_width);
	const int skirt_edge_y = MIN(p_height, half_height + skirt_height);

	const Image::Format src_format = p_src[0]->get_format();
	const int noise_channels = get_format_pixel_size(src_format);

	for (const Ref<Image> &image : p_src) {
		ERR_FAIL_COND_V(
				!image.is_valid() || image->get_width() != src_width || image->get_height() != src_height || image->get_format() != src_format,
				Vector<Ref<Image>>());
	}

	Vector<Ref<Image>> result_images;
	result_images.resize(src_depth);

	//  First blend across x and y for all slices.
	for (int z = 0; z < src_depth; z++) {
		Ref<Image> src_image = p_src[z];
		const PackedByteArray src_data = src_image->get_data();
		PackedByteArray dest_data;
		dest_data.resize(p_width * p_height * noise_channels);
		{
			const ImageBuffer src_reader = {
				const_cast<uint8_t *>(src_data.ptr()),
				src_width,
				src_height,
				noise_channels,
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
				noise_channels,
			};
			// `dest_reader` is a readable pointer to `dest_writer`, i.e. what has already been
			// written to the output buffer.
			const ImageBuffer dest_reader = {
				const_cast<uint8_t *>(dest_data.ptr()),
				p_width,
				p_height,
				noise_channels,
			};

			// Swap the quadrants to make edges seamless.
			SwizzleQ14Task swizzle_q14_task = {
				src_reader,
				dest_writer,
				p_width,
			};
			Helper::ParallelFor(p_height, &SwizzleQ14Task::process, &swizzle_q14_task);

			// Blend the vertical skirt over the middle seam.
			BlendVerticalTask blend_vertical_task = {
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
			Helper::ParallelFor(blend_vertical_task.repeats(), &BlendVerticalTask::process,
					&blend_vertical_task);

			// Blend the horizontal skirt over the middle seam.
			BlendHorizontalTask blend_horizontal_task = {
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
			Helper::ParallelFor(blend_horizontal_task.repeats(), &BlendHorizontalTask::process,
					&blend_horizontal_task);

			// Fill in the center square. dest_writer starts at the top left of Q4, which is the
			// equivalent of the top left of s3, unless a modulo is used.
			BlendSquareTask blend_square_task = {
				src_reader,
				dest_writer,
				half_width,
				half_height,
				skirt_edge_x,
				skirt_edge_y,
				skirt_width,
				skirt_height,
			};
			Helper::ParallelFor(blend_square_task.repeats(), &BlendSquareTask::process,
					&blend_square_task);
		}
		const Ref<Image> result_image = Image::create_from_data(p_width, p_height, false, src_format, dest_data);
		src_image.unref();
		result_images.write[z] = result_image;
	}

	// Now blend across z.
	if (p_depth > 1) {
		const int skirt_depth = MAX(1, p_depth * p_blend_skirt);
		const int half_depth = p_depth * 0.5;
		const int skirt_edge_z = half_depth + skirt_depth;

		// Swap halves on depth.
		for (int i = 0; i < half_depth; i++) {
			const Ref<Image> img = result_images[i];
			result_images.write[i] = result_images[i + half_depth];
			result_images.write[i + half_depth] = img;
		}

		Vector<Ref<Image>> result_images_with_depth = result_images;
		result_images_with_depth.resize(p_depth);

		// Scale seamless generation to third dimension.
		for (int z = half_depth; z < skirt_edge_z; z++) {
			const int alpha = calculate_alpha(z, half_depth, skirt_depth);

			const PackedByteArray img = result_images[z % p_depth]->get_data();
			const PackedByteArray skirt = result_images[z - half_depth + p_depth]->get_data();

			PackedByteArray dest_data;
			dest_data.resize(result_images[0]->get_width() * result_images[0]->get_height() *
					get_format_pixel_size(result_images[0]->get_format()));

			for (int i = 0; i < img.size(); i++) {
				const uint8_t fg = skirt[i];
				const uint8_t bg = img[i];

				const uint16_t a = alpha + 1;
				const uint16_t inv_a = 256 - alpha;

				const uint8_t out = static_cast<uint8_t>((a * fg + inv_a * bg) >> 8);

				dest_data.set(i, out);
			}

			Ref<Image> result_image = Image::create_from_data(p_width, p_height, false,
					src_format, dest_data);
			result_images_with_depth.write[z % p_depth] = result_image;
		}
		return result_images_with_depth;
	}
	return result_images;
}
} //namespace ApplySeamless