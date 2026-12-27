using System.Numerics;

namespace PxFoliage;

public record struct Instance(StudioModel Model, Vector3 Origin, float Yaw, float Scale);

/// <summary>Keeps bushes and trees apart, like CFoliageSpacing in game_shared/foliage_profiles.h.</summary>
public sealed class Spacing
{
	const float MinReach = 28, Share = 0.65f;
	readonly Dictionary<(int, int), List<(Vector3 at, float reach)>> cells = [];
	float widest;

	static int Cell(float v) => (int)(v / 256 + 4096);

	/// <summary>False: there is already a plant, else the place is taken now.</summary>
	public bool Take(Vector3 at, float reach)
	{
		if (reach <= MinReach)
			return true;
		float range = (reach + widest) * Share;
		for (int x = Cell(at.X - range); x <= Cell(at.X + range); x++)
			for (int y = Cell(at.Y - range); y <= Cell(at.Y + range); y++)
				if (cells.TryGetValue((x, y), out var found))
					foreach (var (other, size) in found)
					{
						float distance = (reach + size) * Share, dx = at.X - other.X, dy = at.Y - other.Y;
						if (dx * dx + dy * dy < distance * distance && MathF.Abs(at.Z - other.Z) < 256)
							return false;
					}
		var key = (Cell(at.X), Cell(at.Y));
		if (!cells.TryGetValue(key, out var list))
			cells[key] = list = [];
		list.Add((at, reach));
		widest = MathF.Max(widest, reach);
		return true;
	}
}

public static class PlantScatter
{
	/// <summary>Bushes and trees keep apart; the order of the places is by chance, so that the mix stays.</summary>
	public static List<Instance> Thin(List<Instance> plants)
	{
		var spacing = new Spacing();
		var keep = new bool[plants.Count];
		foreach (int i in Enumerable.Range(0, plants.Count).OrderBy(i => plants[i].Yaw))
			keep[i] = spacing.Take(plants[i].Origin, plants[i].Model.Reach * plants[i].Scale);
		return plants.Where((_, i) => keep[i]).ToList();
	}

	const float AreaUnit = 1024 * 1024;

	// same generator and noise as client/render/gl_foliage.cpp
	static float Random(ref uint seed)
	{
		seed ^= seed << 13;
		seed ^= seed >> 17;
		seed ^= seed << 5;
		return (seed >> 8) * (1.0f / 16777216.0f);
	}

	static float Noise(float x, float y, uint seed)
	{
		int cx = (int)MathF.Floor(x), cy = (int)MathF.Floor(y);
		float Corner(int dx, int dy)
		{
			unchecked
			{
				uint h = ((uint)(cx + dx) * 374761393u + (uint)(cy + dy) * 668265263u) ^ seed;
				h = (h ^ (h >> 13)) * 1274126177u;
				return ((h ^ (h >> 16)) & 0xFFFF) * (1.0f / 65535.0f);
			}
		}
		float u = x - cx, v = y - cy;
		u = u * u * (3 - 2 * u);
		v = v * v * (3 - 2 * v);
		float low = Corner(0, 0) + (Corner(1, 0) - Corner(0, 0)) * u;
		float high = Corner(0, 1) + (Corner(1, 1) - Corner(0, 1)) * u;
		return low + (high - low) * v;
	}

	/// <summary>Plants on a flat square around the origin, as they would grow on a texture.</summary>
	public static List<Instance> Square(Library library, IReadOnlyList<Plant> plants, float size, float factor = 1)
	{
		var found = new List<Instance>();
		float half = size / 2;
		uint line = 0;
		foreach (var plant in plants)
		{
			var model = library.Model(plant.Model);
			if (model == null)
				continue;
			uint seed = unchecked(((uint)Math.Abs(plant.Seed) + 1) * 2654435761u + ++line);
			uint groups = seed;
			float open = 0;
			for (int triangle = 0; triangle < 2; triangle++)
			{
				var v0 = new Vector3(-half, -half, 0);
				var e1 = triangle == 0 ? new Vector3(size, 0, 0) : new Vector3(size, size, 0);
				var e2 = triangle == 0 ? new Vector3(size, size, 0) : new Vector3(0, size, 0);
				open += size * size * 0.5f * MathF.Max(0, plant.Density * factor) / AreaUnit;
				for (; open >= 1 && found.Count < 40000; open -= 1)
				{
					float u = Random(ref seed), v = Random(ref seed);
					if (u + v > 1)
					{
						u = 1 - u;
						v = 1 - v;
					}
					var origin = v0 + e1 * u + e2 * v;
					if (plant.Groups > 0 && Noise(origin.X / plant.Groups, origin.Y / plant.Groups, groups) < 0.6f)
						continue;
					float yaw = Random(ref seed) * MathF.Tau;
					float scale = Math.Clamp(plant.MinScale + (plant.MaxScale - plant.MinScale) * Random(ref seed), 0.01f, 16);
					found.Add(new Instance(model, origin, yaw, scale));
				}
			}
		}
		return Thin(found);
	}
}
