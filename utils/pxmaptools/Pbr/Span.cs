// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using TorchSharp;
using static TorchSharp.torch;
using F = TorchSharp.torch.nn.functional;

namespace PxPbr;

/// <summary>
/// The network of the PBRify models, SPAN (Swift Parameter-free Attention Network) without upscaling.
/// Only the weights are read from the file, nothing of it is executed.
/// </summary>
sealed class Span
{
	readonly Dictionary<string, Tensor> _weights;

	public Span(string path, Device device)
	{
		_weights = Weights.Load(path, device);
		if (!_weights.ContainsKey("conv_1.sk.weight"))
			throw new InvalidDataException($"{path}: not a SPAN model");
	}

	Tensor Conv(Tensor x, string name, long padding = 0) =>
		F.conv2d(x, _weights[name + ".weight"], _weights[name + ".bias"], padding: new[] { padding, padding });

	// three convolutions in a row and a shortcut, as in training
	Tensor Conv3(Tensor x, string name)
	{
		var wide = F.pad(x, new long[] { 1, 1, 1, 1 });
		var out_ = Conv(Conv(Conv(wide, name + ".conv.0"), name + ".conv.1"), name + ".conv.2");
		return out_ + Conv(x, name + ".sk");
	}

	(Tensor Out, Tensor First) Block(Tensor x, string name)
	{
		var first = F.silu(Conv3(x, name + ".c1_r"));
		var second = F.silu(Conv3(first, name + ".c2_r"));
		var third = Conv3(second, name + ".c3_r");
		return ((third + x) * (third.sigmoid() - 0.5f), first);
	}

	/// <summary>An image (1, 3, height, width) with values 0 to 1 in, the map of the same size out.</summary>
	public Tensor Run(Tensor image)
	{
		// PBRify takes the image as it is, without the mean color and range of other SPAN models
		var x = image;
		var feature = Conv3(x, "conv_1");
		var first = Block(feature, "block_1").Out;
		var current = first;
		Tensor inner = first;
		for (int i = 2; i <= 6; i++)
			(current, inner) = Block(current, $"block_{i}");
		current = Conv3(current, "conv_2");
		var joined = Conv(cat(new[] { feature, current, first, inner }, 1), "conv_cat");
		return Conv(joined, "upsampler.0", 1).clamp(0, 1);
	}
}
