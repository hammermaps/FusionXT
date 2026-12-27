// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Numerics;
using PxMapTools;

namespace PxBrush;

/// <summary>A picture of the brushes without the game: from the front, turned, and opened.</summary>
public static class Preview
{
	const int Width = 400, Height = 560;

	public static void Write(Model model, Recipe recipe, string path)
	{
		var image = new byte[Width * 3 * Height * 3];
		Array.Fill(image, (byte)190);
		bool turns = recipe.Entity?.Class == "func_door_rotating";
		Draw(model, image, 0, 0, 0);
		Draw(model, image, 1, 0.6f, 0);
		Draw(model, image, 2, 0.6f, turns ? model.OpenYaw * MathF.PI / 180 * 0.7f : 0);
		Png.Write(path, Width * 3, Height, 3, 8, image);
	}

	static void Draw(Model model, byte[] image, int column, float view, float open)
	{
		var depth = new float[Width * Height];
		Array.Fill(depth, float.MaxValue);
		Vector3 centre = (model.Min + model.Max) / 2;
		float scale = 0.85f * MathF.Min(Width / MathF.Max(model.Max.X - model.Min.X, 1), Height / MathF.Max(model.Max.Z - model.Min.Z, 1));
		var turn = Matrix4x4.CreateRotationZ(view);
		var door = Matrix4x4.CreateRotationZ(open);
		foreach (Solid solid in model.Solids)
		{
			Vector3 World(Vector3 p) => solid.Moving && open != 0 ? Vector3.Transform(p - model.Hinge, door) + model.Hinge : p;
			foreach (Face face in solid.Faces)
			{
				Vector3 normal = Vector3.TransformNormal(solid.Moving && open != 0 ? Vector3.TransformNormal(face.Normal, door) : face.Normal, turn);
				if (normal.Y >= -0.001f)
					continue;	// turned away
				float light = 0.45f + 0.55f * MathF.Max(0, Vector3.Dot(normal, Vector3.Normalize(new Vector3(-0.4f, -1, 0.5f))));
				Picture texture = model.Textures[face.Texture];
				var points = face.Points.Select(p =>
				{
					Vector3 v = Vector3.Transform(World(p) - centre, turn);
					return (screen: new Vector3(Width / 2 + v.X * scale, Height / 2 - v.Z * scale, v.Y),
						texel: new Vector2(Vector3.Dot(p, face.U) / face.ScaleU + face.ShiftU, Vector3.Dot(p, face.V) / face.ScaleV + face.ShiftV));
				}).ToArray();
				for (int i = 1; i + 1 < points.Length; i++)
				{
					var (a, b, c) = (points[0], points[i], points[i + 1]);
					float area = (b.screen.X - a.screen.X) * (c.screen.Y - a.screen.Y) - (b.screen.Y - a.screen.Y) * (c.screen.X - a.screen.X);
					if (MathF.Abs(area) < 0.01f)
						continue;
					int left = (int)MathF.Max(0, MathF.Min(a.screen.X, MathF.Min(b.screen.X, c.screen.X)));
					int right = (int)MathF.Min(Width - 1, MathF.Max(a.screen.X, MathF.Max(b.screen.X, c.screen.X)));
					int top = (int)MathF.Max(0, MathF.Min(a.screen.Y, MathF.Min(b.screen.Y, c.screen.Y)));
					int bottom = (int)MathF.Min(Height - 1, MathF.Max(a.screen.Y, MathF.Max(b.screen.Y, c.screen.Y)));
					for (int y = top; y <= bottom; y++)
						for (int x = left; x <= right; x++)
						{
							float px = x + 0.5f, py = y + 0.5f;
							float wb = ((px - a.screen.X) * (c.screen.Y - a.screen.Y) - (py - a.screen.Y) * (c.screen.X - a.screen.X)) / area;
							float wc = ((b.screen.X - a.screen.X) * (py - a.screen.Y) - (b.screen.Y - a.screen.Y) * (px - a.screen.X)) / area;
							float wa = 1 - wb - wc;
							if (wa < -0.001f || wb < -0.001f || wc < -0.001f)
								continue;
							float z = wa * a.screen.Z + wb * b.screen.Z + wc * c.screen.Z;
							if (z >= depth[y * Width + x])
								continue;
							depth[y * Width + x] = z;
							Vector2 t = a.texel * wa + b.texel * wb + c.texel * wc;
							int u = ((int)MathF.Floor(t.X) % texture.Width + texture.Width) % texture.Width;
							int v = ((int)MathF.Floor(t.Y) % texture.Height + texture.Height) % texture.Height;
							int at = (y * Width * 3 + column * Width + x) * 3;
							for (int k = 0; k < 3; k++)
								image[at + k] = (byte)MathF.Min(255, texture.Pixels[(v * texture.Width + u) * 3 + k] * light);
						}
				}
			}
		}
	}
}
