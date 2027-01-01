// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Globalization;
using PxMaterials;
using TorchSharp;
using static TorchSharp.torch;

namespace PxPbr;

static class Program
{
	const int Tile = 256, Border = 24;

	static int Main(string[] args)
	{
		if (args.Length < 3 || args[0] is not ("textures" or "models"))
		{
			Console.Error.WriteLine("pxpbr textures|models <source folder> <output folder> [options]");
			Console.Error.WriteLine("  --weights <folder>   the PBRify models (.pth)");
			Console.Error.WriteLine("  --smoothness <f>     scale of the smoothness, default 1");
			Console.Error.WriteLine("  --height             write <name>_hmap.dds too");
			Console.Error.WriteLine("  --only-height        only write the height maps (and the gloss maps of --metal)");
			Console.Error.WriteLine("  --coarse <file>      names of textures whose normal maps get a coarse, strong relief");
			Console.Error.WriteLine("  --metal <file>       names of the metal textures, one per line");
			Console.Error.WriteLine("  --metalness <f>      how metallic they are, default 0.85");
			Console.Error.WriteLine("  --cpu                don't use the graphics card");
			return 2;
		}
		string Option(string name, string fallback)
		{
			int at = Array.IndexOf(args, name);
			return at >= 0 && at + 1 < args.Length ? args[at + 1] : fallback;
		}
		bool models = args[0] == "models";
		bool onlyHeight = args.Contains("--only-height");
		bool writeHeight = onlyHeight || args.Contains("--height");
		float smoothness = float.Parse(Option("--smoothness", "1"), CultureInfo.InvariantCulture);
		float metalness = float.Parse(Option("--metalness", "0.85"), CultureInfo.InvariantCulture);
		string floorList = Option("--coarse", "");
		var coarse = floorList.Length > 0 ? new HashSet<string>(File.ReadLines(floorList).Select(l => l.Trim().ToLowerInvariant())) : new HashSet<string>();
		string list = Option("--metal", "");
		var metals = list.Length > 0 ? new HashSet<string>(File.ReadLines(list).Select(l => l.Trim().ToLowerInvariant())) : new HashSet<string>();
		string weights = Option("--weights", Path.Combine(AppContext.BaseDirectory, "pbrify"));

		var device = !args.Contains("--cpu") && cuda.is_available() ? CUDA : CPU;
		Console.WriteLine(device.type == DeviceType.CUDA ? "on the graphics card" : "on the processor, this is slow");

		Span normal, roughness, height;
		try
		{
			normal = new Span(Path.Combine(weights, "1x-PBRify_NormalV3.pth"), device);
			roughness = new Span(Path.Combine(weights, "1x-PBRify_RoughnessV2.pth"), device);
			height = new Span(Path.Combine(weights, "1x-PBRify_Height.pth"), device);
		}
		catch (Exception e) when (e is IOException or InvalidDataException)
		{
			Console.Error.WriteLine($"{e.Message}\nThe models come with the release of Kim2091/PBRify_Remix (CC0), see the README.");
			return 1;
		}

		int written = 0, failed = 0;
		var clock = System.Diagnostics.Stopwatch.StartNew();
		using var nograd = no_grad();
		foreach (var file in Directory.EnumerateFiles(args[1], models ? "*.mdl" : "*.tga").Order())
		{
			try
			{
				string name = Path.GetFileNameWithoutExtension(file).ToLowerInvariant();
				IEnumerable<(string, Picture)> pictures;
				if (models)
				{
					if (name.EndsWith('t') && File.Exists(file[..^5] + ".mdl"))
						name = name[..^1];
					pictures = Sources.ModelTextures(file).Select(t => (Path.Combine(name, t.Item1), t.Item2));
				}
				else
				{
					// no relief and no shine for sky and liquids
					if (name.StartsWith('!') || name == "sky" || name.StartsWith("water"))
						continue;
					var read = Sources.ReadTga(file);
					if (name.StartsWith('{'))
						Sources.CutOut(read);
					pictures = new[] { (name, read) };
				}
				foreach (var (target, picture) in pictures)
				{
					using var scope = NewDisposeScope();
					var image = ToTensor(picture, device);
					string path = Path.Combine(args[2], target);
					var high = Run(height, image, !models).mean(new long[] { 1 }, true);
					bool metal = !models && metals.Contains(target);
					if (!onlyHeight)
					{
						// the model draws green downwards, the renderer wants it upwards
						var normals = Run(normal, image, !models);
						normals.select(1, 1).neg_().add_(1);
						if (!models && coarse.Contains(target))
							normals = Coarsen(normals, high, true);
						Dds.WriteNormal(path + "_norm.dds", ToPicture(normals));
					}
					if (!onlyHeight || metal)
					{
						var smooth = ((1 - Run(roughness, image, !models).mean(new long[] { 1 }, true)) * smoothness).clamp(0, 1);
						var shine = metal ? Metalness(image) * metalness : zeros_like(smooth);
						// R smoothness, G metal, B occlusion, A strength of the highlights
						var gloss = cat(new[] { smooth, shine, Occlusion(high, !models), ones_like(smooth) }, 1);
						Dds.WriteColor(path + "_gloss.dds", ToPicture(gloss));
					}
					// cut out textures have no depth
					if (writeHeight && !Path.GetFileName(target).StartsWith('{'))
					{
						var deep = Stretch(high);
						Dds.WriteColor(path + "_hmap.dds", ToPicture(cat(new[] { deep, deep, deep }, 1)));
					}
					if (++written % 100 == 0)
						Console.WriteLine($"{written} textures, {clock.Elapsed:mm\\:ss}");
				}
			}
			catch (Exception e) when (e is InvalidDataException or ArgumentException or IndexOutOfRangeException)
			{
				Console.Error.WriteLine($"{file}: {e.Message}");
				failed++;
			}
		}
		Console.WriteLine($"{written} textures in {clock.Elapsed:mm\\:ss}, {failed} files failed");
		return failed == 0 ? 0 : 1;
	}

	static Tensor ToTensor(Picture picture, Device device) =>
		tensor(picture.Pixels, new long[] { picture.Height, picture.Width, 4 })
			.to(device).narrow(2, 0, 3).permute(2, 0, 1).unsqueeze(0).to(ScalarType.Float32) / 255f;

	static Picture ToPicture(Tensor map)
	{
		long height = map.shape[2], width = map.shape[3];
		if (map.shape[1] == 3)
			map = cat(new[] { map, ones_like(map.narrow(1, 0, 1)) }, 1);
		var bytes = (map * 255f + 0.5f).clamp(0, 255).to(ScalarType.Byte).squeeze(0).permute(1, 2, 0).contiguous().cpu();
		return new Picture((int)width, (int)height, bytes.data<byte>().ToArray());
	}

	// textures of the world repeat, so their borders continue on the other side
	static Tensor Take(Tensor image, long y, long x, long height, long width, bool repeat)
	{
		long h = image.shape[2], w = image.shape[3];
		var rows = arange(y, y + height, ScalarType.Int64, image.device);
		var columns = arange(x, x + width, ScalarType.Int64, image.device);
		rows = repeat ? rows.remainder(h) : rows.clamp(0, h - 1);
		columns = repeat ? columns.remainder(w) : columns.clamp(0, w - 1);
		return image.index_select(2, rows).index_select(3, columns);
	}

	// in tiles of one size, so that a small graphics card is enough and its memory doesn't fall apart
	static Tensor Run(Span net, Tensor image, bool repeat)
	{
		long h = image.shape[2], w = image.shape[3];
		var result = zeros_like(image);
		for (long y = 0; y < h; y += Tile)
			for (long x = 0; x < w; x += Tile)
			{
				using var scope = NewDisposeScope();
				long th = Math.Min(Tile, h - y), tw = Math.Min(Tile, w - x);
				var map = net.Run(Take(image, y - Border, x - Border, Tile + 2 * Border, Tile + 2 * Border, repeat));
				result.narrow(2, y, th).narrow(3, x, tw).copy_(map.narrow(2, Border, th).narrow(3, Border, tw));
			}
		return result;
	}

	// bare metal is grey: paint, rust and the dark holes of gratings are not metallic
	static Tensor Metalness(Tensor image)
	{
		var high = image.amax(new long[] { 1 }, true);
		var low = image.amin(new long[] { 1 }, true);
		var saturation = (high - low) / (high + 0.001f);
		return (1 - (saturation - 0.15f) * 3).clamp(0, 1) * ((high - 0.08f) * 5).clamp(0, 1);
	}

	// the highest places lie in the surface, flat maps get more depth, but not more than twice
	static Tensor Stretch(Tensor height)
	{
		var sorted = height.flatten().sort().Values;
		long count = sorted.shape[0];
		float low = sorted[count / 50].ToSingle(), top = sorted[count - 1 - count / 50].ToSingle();
		float scale = Math.Clamp(1f / Math.Max(top - low, 0.01f), 1f, 2f);
		return (1 - (top - height) * scale).clamp(0, 1);
	}

	// the network draws fine grain: take the slopes of the smoothed height over several texels as well,
	// so that plates and joints are still seen from the distance
	static Tensor Coarsen(Tensor normals, Tensor height, bool repeat)
	{
		long h = height.shape[2], w = height.shape[3];
		long step = Math.Max(2, Math.Max(h, w) / 128), radius = step;
		var smooth = nn.functional.avg_pool2d(Take(height, -radius, -radius, h + 2 * radius, w + 2 * radius, repeat), radius * 2 + 1, 1);
		var left = Take(smooth, 0, -step, h, w, repeat);
		var right = Take(smooth, 0, step, h, w, repeat);
		var above = Take(smooth, -step, 0, h, w, repeat);
		var below = Take(smooth, step, 0, h, w, repeat);
		var n = normals * 2 - 1;
		var z = n.narrow(1, 2, 1).clamp(0.2, 1);
		// green points upwards in the picture
		var x = n.narrow(1, 0, 1) / z * 1.5f + (left - right) * 6f;
		var y = n.narrow(1, 1, 1) / z * 1.5f + (below - above) * 6f;
		var bent = cat(new[] { x, y, ones_like(x) }, 1);
		bent /= bent.pow(2).sum(1, true).sqrt();
		return bent * 0.5f + 0.5f;
	}

	// what lies lower than its surroundings gets less of the light from around
	static Tensor Occlusion(Tensor height, bool repeat)
	{
		const int Radius = 8;
		var around = nn.functional.avg_pool2d(Take(height, -Radius, -Radius, height.shape[2] + 2 * Radius, height.shape[3] + 2 * Radius, repeat), Radius * 2 + 1, 1);
		return (1 - (around - height).clamp(0, 1) * 1.5f).clamp(0.4, 1);
	}
}
