using PxMapTools;

namespace PxLandscape;

/// <summary>Ground textures and skies of the tool, painted into the game folder when they are missing.</summary>
public static class Assets
{
	public const string Wad = "landscape.wad";
	/// <summary>Its color in the game is set in scripts/liquid_colors.json.</summary>
	public const string Water = "!ls_water";

	public static readonly string[] Skies = ["day", "dusk", "overcast"];

	static TextureSpec Ground(string name, int seed, float[] second, params float[][] colors) => new()
	{
		Name = name, Kind = "rock", Size = 512, WadSize = 256, Seed = seed, Colors = [.. colors], Second = second, Amount = 0.45f, Bump = 1.4f, Smooth = 0.08f
	};

	static readonly TextureSpec[] Textures =
	[
		Ground("ls_grass", 11, [96, 98, 40], [36, 58, 24], [62, 92, 34], [86, 116, 44], [112, 138, 58]),
		Ground("ls_dirt", 12, [62, 74, 32], [46, 34, 24], [78, 58, 38], [100, 78, 52], [124, 100, 70]),
		Ground("ls_rock", 13, [92, 88, 80], [64, 62, 60], [104, 100, 94], [134, 128, 118], [164, 156, 142]),
		Ground("ls_rockdark", 14, [66, 50, 44], [34, 30, 30], [62, 54, 50], [88, 76, 68], [112, 98, 86]),
		Ground("ls_sand", 15, [170, 134, 88], [150, 118, 76], [184, 150, 100], [202, 170, 118], [218, 188, 138]),
		Ground("ls_snow", 16, [196, 208, 224], [190, 200, 216], [214, 222, 234], [232, 236, 244], [248, 250, 252]),
		Ground(Water, 17, [34, 96, 104], [22, 62, 92], [30, 80, 112], [38, 96, 126], [52, 114, 138]),
	];

	static SkySpec Sky(string name)
	{
		var sky = new SkySpec { Size = 1024, Seed = 3 };
		switch (name)
		{
		case "dusk":
			sky.Gradient = [[-90, 40, 20, 26], [-3, 92, 34, 26], [2, 226, 80, 28], [6, 176, 56, 38], [12, 108, 44, 58], [24, 68, 42, 70], [60, 44, 34, 60], [90, 34, 27, 48]];
			sky.Sun = new Glow { Yaw = 58, Elevation = 2, Color = [120, 70, 20], Width = 30 };
			sky.Clouds = new Clouds { Amount = 0.5f, Scale = 1.5f, Stretch = 2.2f, Yaw = -32, Lit = [250, 96, 36], Dark = [58, 40, 64], LitHeight = 13 };
			break;
		case "overcast":
			sky.Gradient = [[-90, 80, 84, 90], [0, 158, 164, 172], [20, 128, 136, 148], [90, 92, 100, 114]];
			sky.Sun = new Glow { Yaw = 40, Elevation = 40, Color = [20, 20, 20], Width = 60 };
			sky.Clouds = new Clouds { Amount = 0.85f, Scale = 1.1f, Stretch = 1.4f, Lit = [196, 200, 208], Dark = [112, 118, 130], LitHeight = 40 };
			break;
		default:
			sky.Gradient = [[-90, 110, 120, 130], [0, 190, 208, 228], [12, 140, 182, 232], [45, 80, 132, 212], [90, 56, 104, 188]];
			sky.Sun = new Glow { Yaw = 40, Elevation = 42, Color = [255, 240, 200], Width = 9 };
			sky.Clouds = new Clouds { Amount = 0.35f, Scale = 1.4f, Stretch = 1.6f, Lit = [255, 255, 255], Dark = [170, 186, 210], LitHeight = 30 };
			break;
		}
		return sky;
	}

	public static void WriteTextures(string gameDir)
	{
		string wadPath = Path.Combine(gameDir, Wad);
		if (File.Exists(wadPath))
			return;
		string folder = Path.Combine(gameDir, "textures");
		Directory.CreateDirectory(folder);
		var wad = new WadWriter();
		foreach (var texture in Textures)
			TexturePainter.Write(texture, folder, wad);
		wad.Save(wadPath);
	}

	public static void WriteSky(string gameDir, string name)
	{
		string folder = Path.Combine(gameDir, "gfx/env");
		var spec = Sky(name);
		Directory.CreateDirectory(folder);
		for (int face = 0; face < 6; face++)
		{
			string path = Path.Combine(folder, "ls_" + name + SkyPainter.Faces[face] + ".png");
			if (!File.Exists(path))
				Png.Write(path, spec.Size, spec.Size, 3, 8, SkyPainter.Paint(spec, face));
		}
	}

	public static WadReader OpenWads(string gameDir)
	{
		var wads = new WadReader();
		foreach (string name in new[] { Wad, "develops.wad", "coldstart.wad" })
		{
			string path = Path.Combine(gameDir, name);
			if (File.Exists(path))
				wads.Open(path);
		}
		return wads;
	}
}
