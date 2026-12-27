using System.Diagnostics;
using System.Globalization;
using System.Numerics;
using System.Text;
using System.Text.Json;
using PxMapTools;

namespace PxLandscape;

public static class Export
{
	static string N(float v) => v.ToString("0.##", CultureInfo.InvariantCulture);

	/// <summary>Writes maps/&lt;name&gt;.map with its textures, sky and vegetation; returns the path.</summary>
	public static string Map(Project project, string gameDir, out int brushes)
	{
		if (project.Name.Length == 0 || project.Name.Any(c => !char.IsAsciiLetterOrDigit(c) && c != '_' && c != '-'))
			throw new InvalidDataException("the name of a map consists of letters, digits, _ and -");
		Assets.WriteTextures(gameDir);
		Assets.WriteSky(gameDir, project.Sky);

		var copy = project.Clone();
		var spec = copy.Terrain;
		var ground = new Ground(copy, gameDir);
		if (spec.Sky != null)
		{
			spec.Sky.Top = MathF.Ceiling(ground.High / 64) * 64 + 1024;
			spec.Sky.Bottom = MathF.Floor((ground.Low - spec.Thickness) / 64) * 64 - 256;
		}

		var (light, diffuse, pitch, fog) = copy.Sky switch
		{
			"dusk" => ("255 150 90 110", "120 110 170 55", -18, "112 70 72"),
			"overcast" => ("220 225 235 130", "170 185 210 170", -55, "150 158 168"),
			_ => ("255 232 200 130", "160 190 255 65", -48, "172 196 220"),
		};
		var map = new StringBuilder();
		map.Append("// made by pxlandscape, change the project and export again\n{\n\"classname\" \"worldspawn\"\n");
		map.Append($"\"wad\" \"{Assets.Wad};develops.wad;coldstart.wad;zhlt.wad\"\n\"skyname\" \"ls_{copy.Sky}\"\n\"maxrange\" \"16384\"\n");
		if (copy.Fog > 0)
			map.Append($"\"fog\" \"{fog} {N(copy.Fog)}\"\n\"fog_start\" \"900\"\n\"fog_height\" \"{N(MathF.Max(500, ground.Low + 800))}\"\n");
		map.Append("}\n");
		void Entity(string className, params (string key, string value)[] keys)
		{
			map.Append($"{{\n\"classname\" \"{className}\"\n");
			foreach (var (key, value) in keys)
				map.Append($"\"{key}\" \"{value}\"\n");
			map.Append("}\n");
		}
		Entity("light_environment", ("_light", light), ("_diffuse_light", diffuse), ("angles", $"{pitch} 40 0"), ("pitch", $"{pitch}"),
			("origin", $"0 0 {N(ground.High + 512)}"));
		var start = new Vector2(copy.Start[0], copy.Start[1]);
		float height = MathF.Max(ground.Terrain.HeightAt(start.X, start.Y), spec.Water?.Level ?? float.MinValue);
		Entity("info_player_start", ("origin", $"{N(start.X)} {N(start.Y)} {N(height + 48)}"), ("angles", $"0 {N(copy.Start[2])} 0"));

		string folder = Path.Combine(gameDir, "maps");
		Directory.CreateDirectory(folder);
		string path = Path.Combine(folder, copy.Name + ".map");
		File.WriteAllText(path, MapWriter.Merge(map.ToString(), ground.Terrain, out brushes));

		var textures = copy.Vegetation.Where(g => g.Profile != "none")
			.ToDictionary(g => g.Texture, g => new Dictionary<string, object> { ["profile"] = g.Profile, ["factor"] = Math.Round(g.Factor, 3) });
		string foliage = Path.Combine(folder, copy.Name + "_foliage.json");
		if (textures.Count > 0)
			File.WriteAllText(foliage, JsonSerializer.Serialize(new { textures }, new JsonSerializerOptions { WriteIndented = true }) + "\n");
		else File.Delete(foliage);
		return path;
	}
}
