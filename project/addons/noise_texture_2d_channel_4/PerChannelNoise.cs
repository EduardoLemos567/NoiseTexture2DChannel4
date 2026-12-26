using System;
using Godot;


// ReSharper disable once CheckNamespace
namespace Addons.NoiseTexture2DChannel4;

public sealed class PerChannelNoise
{
	public static readonly StringName ClassName = "PerChannelNoise";
	private readonly Resource handle;

	public PerChannelNoise()
	{
		if (!ClassDB.ClassExists(ClassName))
			throw new InvalidOperationException($"GDExtension class '{ClassName}' is not registered.");

		handle = ClassDB.Instantiate(ClassName).As<Resource>();
	}

	public PerChannelNoise(Resource handle)
	{
		ArgumentNullException.ThrowIfNull(handle);

		if (!handle.IsClass(ClassName))
			throw new ArgumentException($"The provided handle is not of type '{ClassName}'.", nameof(handle));

		this.handle = handle;
	}

	public Noise Noise
	{
		get => handle.Get(PropertyNames.Noise).As<Noise>();
		set => handle.Set(PropertyNames.Noise, value);
	}

	public bool Seamless
	{
		get => handle.Get(PropertyNames.Seamless).AsBool();
		set => handle.Set(PropertyNames.Seamless, value);
	}

	public float SeamlessBlendSkirt
	{
		get => handle.Get(PropertyNames.SeamlessBlendSkirt).AsSingle();
		set => handle.Set(PropertyNames.SeamlessBlendSkirt, value);
	}

	public bool Inverted
	{
		get => handle.Get(PropertyNames.Inverted).AsBool();
		set => handle.Set(PropertyNames.Inverted, value);
	}

	public bool Normalized
	{
		get => handle.Get(PropertyNames.Normalized).AsBool();
		set => handle.Set(PropertyNames.Normalized, value);
	}

	public Resource AsResource() => handle;

	private static class PropertyNames
	{
		public static readonly StringName Noise = "noise";
		public static readonly StringName Seamless = "seamless";
		public static readonly StringName SeamlessBlendSkirt = "seamless_blend_skirt";
		public static readonly StringName Inverted = "inverted";
		public static readonly StringName Normalized = "normalized";
	}
}