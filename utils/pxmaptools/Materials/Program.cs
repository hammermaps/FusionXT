// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

namespace PxMaterials;

static class Program
{
	static int Main(string[] args)
	{
		if (args.Length < 3 || args[0] is not ("textures" or "models"))
		{
			Console.Error.WriteLine("pxmaterials textures <folder with .tga> <output folder> [--strength 1]");
			Console.Error.WriteLine("pxmaterials models <folder with .mdl> <output folder> [--strength 1]");
			return 2;
		}
		float strength = args.Length > 4 && args[3] == "--strength" ? float.Parse(args[4], System.Globalization.CultureInfo.InvariantCulture) : 1;
		bool models = args[0] == "models";
		int written = 0, failed = 0;

		Parallel.ForEach(Directory.EnumerateFiles(args[1], models ? "*.mdl" : "*.tga").Order(), file =>
		{
			try
			{
				string name = Path.GetFileNameWithoutExtension(file).ToLowerInvariant();
				if (models)
				{
					// big models keep their textures in a second file with a "t" at the end
					if (name.EndsWith('t') && File.Exists(file[..^5] + ".mdl"))
						name = name[..^1];
					foreach (var (texture, picture) in Sources.ModelTextures(file))
					{
						Dds.WriteNormal(Path.Combine(args[2], name, texture + "_norm.dds"), Normals(picture, strength));
						Interlocked.Increment(ref written);
					}
				}
				else
				{
					var picture = Sources.ReadTga(file);
					// "{" textures are cut out where they are pure blue
					if (name.StartsWith('{'))
						Sources.CutOut(picture);
					Dds.WriteColor(Path.Combine(args[2], name + ".dds"), picture);
					// no relief for sky and liquids
					if (!name.StartsWith('!') && name != "sky" && !name.StartsWith("water"))
						Dds.WriteNormal(Path.Combine(args[2], name + "_norm.dds"), Normals(picture, strength));
					Interlocked.Increment(ref written);
				}
			}
			catch (Exception e) when (e is InvalidDataException or ArgumentException or IndexOutOfRangeException)
			{
				Console.Error.WriteLine($"{file}: {e.Message}");
				Interlocked.Increment(ref failed);
			}
		});
		Console.WriteLine($"{written} textures written, {failed} files failed");
		return failed == 0 ? 0 : 1;
	}

	/// <summary>Takes the brightness as height, in a fine and a coarse step. The picture repeats.</summary>
	static Picture Normals(Picture source, float strength)
	{
		int w = source.Width, h = source.Height;
		var height = new float[w * h];
		for (int i = 0; i < height.Length; i++)
			height[i] = (source.Pixels[i * 4] * 0.299f + source.Pixels[i * 4 + 1] * 0.587f + source.Pixels[i * 4 + 2] * 0.114f) / 255f;

		var pixels = new byte[w * h * 4];
		float At(int x, int y) => height[(y % h + h) % h * w + (x % w + w) % w];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				float dx = 0, dy = 0;
				foreach (var (step, part) in new[] { (1, 1.2f), (4, 0.8f) })
				{
					dx += part * (At(x + step, y - step) + 2 * At(x + step, y) + At(x + step, y + step)
						- At(x - step, y - step) - 2 * At(x - step, y) - At(x - step, y + step)) / 4;
					dy += part * (At(x - step, y + step) + 2 * At(x, y + step) + At(x + step, y + step)
						- At(x - step, y - step) - 2 * At(x, y - step) - At(x + step, y - step)) / 4;
				}
				// green points up in the picture
				float nx = -dx * strength, ny = dy * strength;
				float length = MathF.Sqrt(nx * nx + ny * ny + 1);
				int i = (y * w + x) * 4;
				pixels[i] = (byte)MathF.Round((nx / length + 1) * 127.5f);
				pixels[i + 1] = (byte)MathF.Round((ny / length + 1) * 127.5f);
				pixels[i + 2] = (byte)MathF.Round((1 / length + 1) * 127.5f);
				pixels[i + 3] = 255;
			}
		return new Picture(w, h, pixels);
	}
}
