using System.Numerics;
using PxFoliage;
using PxMapTools;

namespace PxLandscape;

public record struct Triangle(Vector3 A, Vector3 B, Vector3 C, string Texture, float Scale, float Slope);

/// <summary>The finished ground of a project, with the textures the compilers would give it.</summary>
public sealed class Ground
{
	public readonly Terrain Terrain;
	public readonly List<Triangle> Triangles = [];
	public float Low = float.MaxValue, High = float.MinValue;

	public Ground(Project project, string folder)
	{
		var spec = project.Terrain;
		Terrain = new Terrain(spec, folder);
		for (int x = 0; x < Terrain.CellsX; x++)
			for (int y = 0; y < Terrain.CellsY; y++)
			{
				Add(spec, Terrain.Corner(x, y, 0), Terrain.Corner(x, y, 1), Terrain.Corner(x, y, 2));
				Add(spec, Terrain.Corner(x, y, 0), Terrain.Corner(x, y, 2), Terrain.Corner(x, y, 3));
			}
	}

	void Add(TerrainSpec spec, Vector3 a, Vector3 b, Vector3 c)
	{
		var normal = Vector3.Normalize(Vector3.Cross(b - a, c - a));
		float slope = MathF.Acos(Math.Clamp(MathF.Abs(normal.Z), 0, 1)) * 180 / MathF.PI;
		var material = MapWriter.MaterialFor(spec, slope, (a + b + c) / 3);
		Triangles.Add(new Triangle(a, b, c, material.Texture, material.Scale, slope));
		Low = MathF.Min(Low, MathF.Min(a.Z, MathF.Min(b.Z, c.Z)));
		High = MathF.Max(High, MathF.Max(a.Z, MathF.Max(b.Z, c.Z)));
	}

	/// <summary>Places of plants, spread like the renderer does it on these triangles.</summary>
	public List<Instance> Plants(Library library, Project project, int limit, out int total)
	{
		var file = library.Files[0];
		var found = new List<Instance>();
		var random = new Random(project.Terrain.Seed);
		var jobs = new List<(Growth growth, Plant plant, List<Triangle> area, double expected)>();
		foreach (var growth in project.Vegetation.Where(g => g.Profile != "none"))
		{
			var area = Triangles.Where(t => t.Texture.Equals(growth.Texture, StringComparison.OrdinalIgnoreCase) && t.Slope <= 45).ToList();
			// on the water texture only floating plants grow, on the open part of its surface
			var surface = new List<Triangle>();
			if (project.Terrain.Water is { } lake && lake.Texture.Equals(growth.Texture, StringComparison.OrdinalIgnoreCase))
				surface = Triangles.Where(t => MathF.Max(t.A.Z, MathF.Max(t.B.Z, t.C.Z)) < lake.Level - 12)
					.Select(t => t with { A = t.A with { Z = lake.Level }, B = t.B with { Z = lake.Level }, C = t.C with { Z = lake.Level } }).ToList();
			foreach (var plant in library.Resolve(file, growth.Profile))
			{
				var where = plant.Floating ? surface : area;
				double size = where.Sum(t => Vector3.Cross(t.B - t.A, t.C - t.A).Length() * 0.5);
				jobs.Add((growth, plant, where, size * plant.Density * growth.Factor / (1024 * 1024)));
			}
		}
		total = (int)Math.Min(jobs.Sum(j => j.expected), 200000);
		float share = total > limit ? limit / (float)total : 1;
		float water = project.Terrain.Water?.Level ?? float.MinValue;
		foreach (var (growth, plant, area, _) in jobs)
		{
			var model = library.Model(plant.Model);
			if (model == null)
				continue;
			float open = 0;
			foreach (var t in area)
			{
				open += Vector3.Cross(t.B - t.A, t.C - t.A).Length() * 0.5f * plant.Density * growth.Factor * share / (1024 * 1024);
				for (; open >= 1; open -= 1)
				{
					float u = random.NextSingle(), v = random.NextSingle();
					if (u + v > 1)
						(u, v) = (1 - u, 1 - v);
					var origin = t.A + (t.B - t.A) * u + (t.C - t.A) * v;
					float scale = plant.MinScale + (plant.MaxScale - plant.MinScale) * random.NextSingle();
					if (plant.Floating || origin.Z > water)
						found.Add(new Instance(model, origin, random.NextSingle() * MathF.Tau, scale));
				}
			}
		}
		return PlantScatter.Thin(found);
	}
}

/// <summary>Colors and pictures of the ground for the two views.</summary>
public sealed class Looks(WadReader wads)
{
	readonly Dictionary<string, PxFoliage.Texture> textures = new(StringComparer.OrdinalIgnoreCase);

	static PxFoliage.Texture Plain(uint color) => new() { Width = 1, Height = 1, Pixels = [color] };

	public PxFoliage.Texture Get(string name)
	{
		lock (textures)
		{
			if (textures.TryGetValue(name, out var texture))
				return texture;
			var source = wads.Read(name);
			if (source == null)
				texture = Plain(0xFF808080);
			else
			{
				// small, else the distant ground flickers
				int width = Math.Min(source.Width, 64), height = Math.Min(source.Height, 64);
				texture = new PxFoliage.Texture { Width = width, Height = height, Pixels = new uint[width * height] };
				int sx = source.Width / width, sy = source.Height / height;
				for (int y = 0; y < height; y++)
					for (int x = 0; x < width; x++)
					{
						int r = 0, g = 0, b = 0;
						for (int j = 0; j < sy; j++)
							for (int i = 0; i < sx; i++)
							{
								int at = ((y * sy + j) * source.Width + x * sx + i) * source.Channels;
								r += source.Pixels[at];
								g += source.Pixels[at + 1];
								b += source.Pixels[at + 2];
							}
						int n = sx * sy;
						texture.Pixels[y * width + x] = 0xFF000000u | (uint)(r / n) << 16 | (uint)(g / n) << 8 | (uint)(b / n);
					}
			}
			return textures[name] = texture;
		}
	}

	public Vector3 Average(string name)
	{
		var pixels = Get(name).Pixels;
		var sum = Vector3.Zero;
		foreach (uint c in pixels)
			sum += new Vector3((c >> 16) & 255, (c >> 8) & 255, c & 255);
		return sum / pixels.Length;
	}

	/// <summary>The ground and the water as a model for the software renderer.</summary>
	public StudioModel Model(Ground ground, Project project)
	{
		var model = new StudioModel();
		var meshes = new Dictionary<string, Mesh>(StringComparer.OrdinalIgnoreCase);
		void Corner(Mesh mesh, Vector3 p, Vector3 normal, float u, float v)
		{
			mesh.Triangles.Add(new PxFoliage.Vertex { Position = p, Normal = normal, U = u, V = v });
			model.Mins = Vector3.Min(model.Mins, p);
			model.Maxs = Vector3.Max(model.Maxs, p);
		}
		foreach (var t in ground.Triangles)
		{
			if (!meshes.TryGetValue(t.Texture, out var mesh))
			{
				meshes[t.Texture] = mesh = new Mesh { Texture = Get(t.Texture) };
				model.Meshes.Add(mesh);
			}
			var normal = Vector3.Normalize(Vector3.Cross(t.B - t.A, t.C - t.A));
			if (normal.Z < 0)
				normal = -normal;
			float size = 256 * t.Scale;
			foreach (var p in new[] { t.A, t.B, t.C })
			{
				var n = Vector3.Abs(normal);
				var uv = n.Z >= 0.5f ? new Vector2(p.X, -p.Y) : n.X > n.Y ? new Vector2(p.Y, -p.Z) : new Vector2(p.X, -p.Z);
				Corner(mesh, p, normal, uv.X / size, uv.Y / size);
			}
		}
		if (project.Terrain.Water is { } water && water.Level > ground.Low)
		{
			var mesh = new Mesh { Texture = Plain(0xFF2E5C7A) };
			model.Meshes.Add(mesh);
			var spec = project.Terrain;
			const int tiles = 24;	// small ones, the clipping at the eye is not exact for huge ones
			float wx = spec.Size[0] / tiles, wy = spec.Size[1] / tiles;
			for (int y = 0; y < tiles; y++)
				for (int x = 0; x < tiles; x++)
				{
					var a = new Vector3(spec.Min[0] + x * wx, spec.Min[1] + y * wy, water.Level);
					foreach (var p in new[] { a, a + new Vector3(wx, 0, 0), a + new Vector3(wx, wy, 0), a, a + new Vector3(wx, wy, 0), a + new Vector3(0, wy, 0) })
						Corner(mesh, p, Vector3.UnitZ, 0, 0);
				}
		}
		return model;
	}
}
