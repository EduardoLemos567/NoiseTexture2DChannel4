using System;
using System.Linq;
using Godot;
using Godot.Collections;


// ReSharper disable once CheckNamespace
namespace Addons.NoiseTexture2DChannel4;

public sealed class NoiseTexture2DChannel4
{
	public static readonly StringName ClassName = "NoiseTexture2DChannel4";
	private readonly Texture2D handle;

	public NoiseTexture2DChannel4()
	{
		if (!ClassDB.ClassExists(ClassName))
			throw new InvalidOperationException($"GDExtension class '{ClassName}' is not registered.");

		handle = ClassDB.Instantiate(ClassName).As<Texture2D>();
	}

	public int Width
	{
		get => handle.Get(PropertyNames.Width).AsInt32();
		set => handle.Set(PropertyNames.Width, value);
	}

	public int Height
	{
		get => handle.Get(PropertyNames.Height).AsInt32();
		set => handle.Set(PropertyNames.Height, value);
	}

	public bool GenerateMipmaps
	{
		get => handle.Get(PropertyNames.GenerateMipmaps).AsBool();
		set => handle.Set(PropertyNames.GenerateMipmaps, value);
	}

	public Gradient ColorRamp
	{
		get => handle.Get(PropertyNames.ColorRamp).As<Gradient>();
		set => handle.Set(PropertyNames.ColorRamp, value);
	}

	public bool In3DSpace
	{
		get => handle.Get(PropertyNames.In3DSpace).AsBool();
		set => handle.Set(PropertyNames.In3DSpace, value);
	}

	public bool AsNormalMap
	{
		get => handle.Get(PropertyNames.AsNormalMap).AsBool();
		set => handle.Set(PropertyNames.AsNormalMap, value);
	}

	public float BumpStrength
	{
		get => handle.Get(PropertyNames.BumpStrength).AsSingle();
		set => handle.Set(PropertyNames.BumpStrength, value);
	}

	public Array<Noise> Noises
	{
		get => handle.Get(PropertyNames.Noises).AsGodotArray<Noise>();
		set => handle.Set(PropertyNames.Noises, value);
	}

	public static Image.Format ExpectedFormat(int size) => ClassDB.ClassCallStatic(ClassName, MethodNames.ExpectedFormat, size).As<Image.Format>();

	public static Array<Image> CustomGetImages(
		PerChannelNoise[] noises,
		int width,
		int height,
		int depth,
		bool in3DSpace)
	{
		var noisesArray = new Array<GodotObject>(noises.Select(n => n.AsResource()));

		return ClassDB.ClassCallStatic(ClassName, MethodNames.CustomGetImages, noisesArray, width, height, depth, in3DSpace)
			.AsGodotArray<Image>();
	}

	public void SetNoiseAt(PerChannelNoise noise, int channel) => handle.Call(MethodNames.SetNoiseAt, noise.AsResource(), channel);

	public void AddNoise(PerChannelNoise noise) => handle.Call(MethodNames.AddNoise, noise.AsResource());

	public PerChannelNoise GetNoiseAt(int channel)
	{
		var noiseHandle = handle.Call(MethodNames.GetNoiseAt, channel).As<Resource>();

		return new(noiseHandle);
	}

	public Texture2D AsTexture2D() => handle;

	private static class PropertyNames
	{
		public static readonly StringName Width = "width";
		public static readonly StringName Height = "height";
		public static readonly StringName GenerateMipmaps = "generate_mipmaps";
		public static readonly StringName ColorRamp = "color_ramp";
		public static readonly StringName In3DSpace = "in_3d_space";
		public static readonly StringName AsNormalMap = "as_normal_map";
		public static readonly StringName BumpStrength = "bump_strength";
		public static readonly StringName Noises = "noises";
	}

	private static class MethodNames
	{
		// ReSharper disable once MemberHidesStaticFromOuterClass
		public static readonly StringName CustomGetImages = "custom_get_images";

		// ReSharper disable once MemberHidesStaticFromOuterClass
		public static readonly StringName ExpectedFormat = "expected_format";
		public static readonly StringName SetNoiseAt = "set_noise_at";
		public static readonly StringName AddNoise = "add_noise";
		public static readonly StringName GetNoiseAt = "get_noise_at";
	}
}