// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Numerics;
using PxMapTools;

namespace PxBrush;

public sealed record Picture(string Name, int Width, int Height, byte[] Pixels);	// RGB

/// <summary>A face with its texture axes as in the Valve 220 format: texel = dot(point, axis) / scale + shift.</summary>
public sealed record Face(Vector3[] Points, Vector3 Normal, string Texture, Vector3 U, Vector3 V, float ShiftU, float ShiftV, float ScaleU, float ScaleV);

public sealed record Solid(List<Face> Faces, bool Moving, Vector3 Min, Vector3 Max);

/// <summary>The brushes and textures made from a recipe. x goes right, y to the back, z up; the object stands on z = 0.</summary>
public sealed class Model
{
	public List<Solid> Solids { get; } = [];
	public Dictionary<string, Picture> Textures { get; } = [];
	/// <summary>The textures with the resolution of the picture, for the renderer of the game.</summary>
	public Dictionary<string, Picture> Detail { get; } = [];
	public Vector3 Hinge { get; private set; }
	public Vector3 Min { get; private set; }
	public Vector3 Max { get; private set; }
	public string Prefix { get; private set; } = "";

	Recipe recipe = null!;
	byte[] image = [];
	int width, height, channels;
	float scale;	// units per pixel
	readonly Dictionary<string, string> made = [];

	public static Model Build(Recipe recipe, int width, int height, int channels, byte[] image)
	{
		var model = new Model
		{
			recipe = recipe, width = width, height = height, channels = channels, image = image,
			scale = recipe.Height / (recipe.FrontView[3] - recipe.FrontView[1]),
			Prefix = recipe.Name[..Math.Min(10, recipe.Name.Length)],
		};
		foreach (var part in recipe.Parts)
			model.Add(part);
		model.Min = model.Solids.Aggregate(new Vector3(float.MaxValue), (m, s) => Vector3.Min(m, s.Min));
		model.Max = model.Solids.Aggregate(new Vector3(float.MinValue), (m, s) => Vector3.Max(m, s.Max));
		model.CheckPlace();
		return model;
	}

	/// <summary>A point of the picture as x and z of the map.</summary>
	Vector2 Place(float px, float py) => new(
		(px - (recipe.FrontView[0] + recipe.FrontView[2]) / 2) * scale,
		(recipe.FrontView[3] - py) * scale);

	static float Grid(float v) => MathF.Round(v);

	void Add(Part part)
	{
		float y0 = Grid(part.Depth[0]), y1 = MathF.Max(Grid(part.Depth[1]), y0 + 1);
		float[] bounds = part.Rect ?? [part.Polygon!.Min(p => p[0]), part.Polygon!.Min(p => p[1]), part.Polygon!.Max(p => p[0]), part.Polygon!.Max(p => p[1])];
		Vector2 low = Place(bounds[0], bounds[3]), high = Place(bounds[2], bounds[1]);
		float x0 = Grid(low.X), x1 = MathF.Max(Grid(high.X), x0 + 1), z0 = Grid(low.Y), z1 = MathF.Max(Grid(high.Y), z0 + 1);

		// two rings of points which are joined by the sides
		Vector3[] first, second;
		if (part.Round is "vertical")
			(first, second) = Ring(new Vector3((x0 + x1) / 2, (y0 + y1) / 2, z0), Vector3.UnitX * (x1 - x0) / 2, Vector3.UnitY * (y1 - y0) / 2, Vector3.UnitZ * (z1 - z0));
		else if (part.Round is "horizontal")
			(first, second) = Ring(new Vector3(x0, (y0 + y1) / 2, (z0 + z1) / 2), Vector3.UnitY * (y1 - y0) / 2, Vector3.UnitZ * (z1 - z0) / 2, Vector3.UnitX * (x1 - x0));
		else if (part.Round is "front")
			(first, second) = Ring(new Vector3((x0 + x1) / 2, y0, (z0 + z1) / 2), Vector3.UnitX * (x1 - x0) / 2, Vector3.UnitZ * (z1 - z0) / 2, Vector3.UnitY * (y1 - y0));
		else
		{
			Vector2[] outline = part.Polygon != null
				? [.. part.Polygon.Select(p => Place(p[0], p[1])).Select(p => new Vector2(Grid(p.X), Grid(p.Y))).Distinct()]
				: [new(x0, z0), new(x1, z0), new(x1, z1), new(x0, z1)];
			if (outline.Length < 3)
				outline = [new(x0, z0), new(x1, z0), new(x1, z1), new(x0, z1)];
			first = [.. outline.Select(p => new Vector3(p.X, y0, p.Y))];
			second = [.. outline.Select(p => new Vector3(p.X, y1, p.Y))];
		}

		var rings = new List<Vector3[]> { first, second };
		for (int i = 0; i < first.Length; i++)
			rings.Add([first[i], first[(i + 1) % first.Length], second[(i + 1) % first.Length], second[i]]);

		Vector3 mid = first.Concat(second).Aggregate(Vector3.Zero, (a, b) => a + b) / (first.Length * 2);
		var faces = new List<Face>();
		foreach (var ring in rings)
		{
			// the normal of the whole polygon, and no face without area
			Vector3 normal = Vector3.Zero;
			for (int i = 1; i + 1 < ring.Length; i++)
				normal += Vector3.Cross(ring[i] - ring[0], ring[i + 1] - ring[0]);
			if (normal.Length() < 0.01f)
				continue;
			normal = Vector3.Normalize(normal);
			if (Vector3.Dot(normal, mid - ring[0]) > 0)
				normal = -normal;
			faces.Add(Paint(part, ring, normal, bounds, x0, x1, z0, z1));
		}
		var all = first.Concat(second).ToArray();
		Solids.Add(new Solid(faces, part.Moving, all.Aggregate(Vector3.Min), all.Aggregate(Vector3.Max)));
	}

	static (Vector3[], Vector3[]) Ring(Vector3 centre, Vector3 a, Vector3 b, Vector3 along)
	{
		const int sides = 8;
		var first = Enumerable.Range(0, sides).Select(i => centre + a * MathF.Cos((i + 0.5f) * MathF.Tau / sides) / MathF.Cos(MathF.PI / sides)
			+ b * MathF.Sin((i + 0.5f) * MathF.Tau / sides) / MathF.Cos(MathF.PI / sides)).ToArray();
		return (first, [.. first.Select(p => p + along)]);
	}

	// what is seen from the front or the back shows the picture, the rest its material
	Face Paint(Part part, Vector3[] ring, Vector3 normal, float[] bounds, float x0, float x1, float z0, float z1)
	{
		if (MathF.Abs(normal.Y) > 0.35f)
		{
			string texture = Crop(bounds);
			Picture picture = Textures[texture];
			float su = (x1 - x0) / picture.Width, sv = (z1 - z0) / picture.Height;
			// mirrored on the back, so writing can be read there too
			Vector3 u = normal.Y < 0 ? Vector3.UnitX : -Vector3.UnitX;
			float shiftU = normal.Y < 0 ? -x0 / su : x1 / su;
			return new Face(ring, normal, texture, u, -Vector3.UnitZ, Wrap(shiftU, picture.Width), Wrap(z1 / sv, picture.Height), su, sv);
		}
		string side = part.Side != null ? Crop(recipe.Materials[part.Side]) : Plain(bounds);
		Vector3 n = Vector3.Abs(normal);
		(Vector3 su3, Vector3 sv3) = n.Z >= n.X ? (Vector3.UnitX, -Vector3.UnitY) : (Vector3.UnitY, -Vector3.UnitZ);
		return new Face(ring, normal, side, su3, sv3, 0, 0, 0.5f, 0.5f);
	}

	static float Wrap(float shift, int size) => shift - MathF.Floor(shift / size) * size;

	static int Round16(float v) => Math.Clamp((int)MathF.Round(v / 16) * 16, 16, 512);

	/// <summary>The texture of a part of the picture, with twice as many texels as units.</summary>
	string Crop(float[] rect)
	{
		string key = string.Join(",", rect);
		if (made.TryGetValue(key, out string? name))
			return name;
		made[key] = name = $"{Prefix}_{Textures.Count:00}";
		Textures[name] = Sample(name, rect, Round16((rect[2] - rect[0]) * scale * 2), Round16((rect[3] - rect[1]) * scale * 2));
		Detail[name] = Sample(name, rect, Math.Max(16, (int)(rect[2] - rect[0])), Math.Max(16, (int)(rect[3] - rect[1])));
		return name;
	}

	/// <summary>One color, the mean of a part of the picture.</summary>
	string Plain(float[] rect)
	{
		string key = "plain " + string.Join(",", rect);
		if (made.TryGetValue(key, out string? name))
			return name;
		made[key] = name = $"{Prefix}_{Textures.Count:00}";
		var one = Sample(name, rect, 1, 1);
		var pixels = new byte[16 * 16 * 3];
		for (int i = 0; i < pixels.Length; i++)
			pixels[i] = (byte)(one.Pixels[i % 3] * 3 / 4);
		Textures[name] = new Picture(name, 16, 16, pixels);
		return name;
	}

	// each texel is the mean of the pixels it covers
	Picture Sample(string name, float[] rect, int w, int h)
	{
		var pixels = new byte[w * h * 3];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				int left = (int)(rect[0] + x * (rect[2] - rect[0]) / w), right = Math.Max(left + 1, (int)(rect[0] + (x + 1) * (rect[2] - rect[0]) / w));
				int top = (int)(rect[1] + y * (rect[3] - rect[1]) / h), bottom = Math.Max(top + 1, (int)(rect[1] + (y + 1) * (rect[3] - rect[1]) / h));
				int r = 0, g = 0, b = 0, count = 0;
				for (int py = top; py < bottom && py < height; py++)
					for (int px = left; px < right && px < width; px++, count++)
					{
						int at = (py * width + px) * channels;
						(r, g, b) = (r + image[at], g + image[at + (channels > 2 ? 1 : 0)], b + image[at + (channels > 2 ? 2 : 0)]);
					}
				count = Math.Max(1, count);
				(pixels[(y * w + x) * 3], pixels[(y * w + x) * 3 + 1], pixels[(y * w + x) * 3 + 2]) = ((byte)(r / count), (byte)(g / count), (byte)(b / count));
			}
		return new Picture(name, w, h, pixels);
	}

	// a moving part must not stick in a fixed one, and the hinge is at the edge of what moves
	void CheckPlace()
	{
		if (recipe.Entity == null)
			return;
		var errors = new List<string>();
		for (int i = 0; i < Solids.Count; i++)
			for (int j = 0; j < Solids.Count; j++)
			{
				Solid a = Solids[i], b = Solids[j];
				Vector3 overlap = Vector3.Min(a.Max, b.Max) - Vector3.Max(a.Min, b.Min);
				if (a.Moving && !b.Moving && overlap.X > 0.5f && overlap.Y > 0.5f && overlap.Z > 0.5f)
					errors.Add($"the moving part \"{recipe.Parts[i].Name}\" overlaps the fixed part \"{recipe.Parts[j].Name}\" by {overlap.X:0} x {overlap.Y:0} x {overlap.Z:0} units");
			}
		if (errors.Count > 0)
			throw new InvalidDataException(string.Join("\n", errors.Take(8)));
		// the largest moving part is the leaf of the door
		Solid leaf = Solids.Where(s => s.Moving).MaxBy(s => (s.Max.X - s.Min.X) * (s.Max.Z - s.Min.Z))!;
		bool right = recipe.Entity.Hinge != "left", back = recipe.Entity.Opens == "back";
		Hinge = new Vector3(right ? leaf.Max.X : leaf.Min.X, back ? leaf.Max.Y : leaf.Min.Y, (leaf.Min.Z + leaf.Max.Z) / 2);
	}

	/// <summary>Degrees about z by which a rotating door opens.</summary>
	public float OpenYaw => (recipe.Entity?.Hinge != "left" ? 1 : -1) * (recipe.Entity?.Opens == "back" ? -90 : 90);

	public (string className, List<(string, string)> keys) Entity()
	{
		EntitySpec spec = recipe.Entity!;
		var keys = new Dictionary<string, string> { ["targetname"] = "" };
		if (spec.Class is "func_door_rotating")
		{
			keys["distance"] = "90";
			keys["speed"] = "120";
			keys["wait"] = "4";
			// one way, opened with the use key
			keys["spawnflags"] = (16 | 256 | (OpenYaw < 0 ? 2 : 0)).ToString();
		}
		else if (spec.Class is "func_door" or "func_button")
		{
			keys["angle"] = spec.Slide switch { "down" => "-2", "left" => "180", "right" => "0", _ => "-1" };
			keys["speed"] = "100";
			keys["wait"] = "4";
			keys["lip"] = "8";
			if (spec.Class == "func_door")
				keys["spawnflags"] = "256";
		}
		foreach (var (key, value) in spec.Keys ?? [])
			keys[key] = value;
		keys.Remove("classname");
		return (spec.Class, [.. keys.Where(k => k.Value.Length > 0).Select(k => (k.Key, k.Value.Replace("\"", "")))]);
	}
}
