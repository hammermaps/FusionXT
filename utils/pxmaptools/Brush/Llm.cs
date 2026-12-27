// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Diagnostics;
using System.Net.Http.Headers;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace PxBrush;

/// <summary>Asks a language model which can see pictures.</summary>
public static class Llm
{
	public static string Prompt(int width, int height) => $$"""
		The picture ({{width}} x {{height}} pixels) shows an object for a level of the game Half-Life. Describe it as brushes for the map editor.
		Answer with one JSON object only, no other text.

		Units: the player is 32 units wide and 72 high, a normal door about 112 to 128 units high, a crate 32 or 64.
		All rectangles [left, top, right, bottom] and points [x, y] are pixels of this picture.

		{
		  "name": "short_name",                      // letters, digits, _
		  "front_view": [left, top, right, bottom],  // the exact outline of the whole object in its straight front view
		  "height": 128,                             // height of front_view in units
		  "materials": { "frame": [l, t, r, b] },    // small clean areas of the front view, used for sides and edges
		  "parts": [
		    { "name": "leaf", "rect": [l, t, r, b], "depth": [4, 10], "side": "frame", "moving": true },
		    { "name": "arm", "polygon": [[x, y], [x, y], [x, y], [x, y]], "depth": [2, 4], "moving": true },
		    { "name": "hinge", "rect": [l, t, r, b], "depth": [2, 5], "round": "vertical", "moving": true }
		  ],
		  "entity": { "class": "func_door_rotating", "hinge": "right", "opens": "front" }
		}

		Rules:
		- Every part is what is seen of it in the front view, drawn out in depth. Its front faces get that area of the picture as texture, so the rectangles must be exact.
		- "depth" is [front, back] in units, 0 is the front of the whole object, larger is further back. Use the top and side views for the depths. At least 1 unit.
		- Things which stick out of a surface (handle, sign, window frame, plates, hinges) are own parts; their back is the front of the surface below them, their front is 1 to 4 units before it.
		- Signs and painted things that do not stick out are not parts, they are in the texture.
		- A polygon must be convex. "round" makes a cylinder: "vertical", "horizontal" or "front" (its axis goes to the viewer).
		- A frame around an opening is several parts (left, right, top, sill) which leave the opening free.
		- "moving": true marks the parts which move together. A moving part must not overlap a fixed one (touching is fine).
		- "entity" only if something moves or is special: func_door_rotating (hinge left/right, opens front/back), func_door (slide up/down/left/right), func_button, func_breakable, func_pushable, func_wall. Leave it out for a fixed object.
		- Keep it simple: 5 to 30 parts, no screws or other details under 2 units.
		""";

	/// <param name="pictures">The first one is the picture of the object.</param>
	public static async Task<string> Ask(string backend, string? model, string prompt, IReadOnlyList<string> pictures)
	{
		if (backend == "claude")
			return await Claude(model, prompt, pictures);
		if (backend == "openai")
			return await OpenAi(model, prompt, pictures);
		throw new InvalidDataException($"unknown --llm \"{backend}\": claude or openai");
	}

	// the command line of Claude Code, with its own login; it may only read the copies of the pictures
	static async Task<string> Claude(string? model, string prompt, IReadOnlyList<string> pictures)
	{
		var folder = Directory.CreateTempSubdirectory("pxbrush");
		try
		{
			var names = new List<string>();
			for (int i = 0; i < pictures.Count; i++)
			{
				names.Add($"picture{i + 1}{Path.GetExtension(pictures[i])}");
				File.Copy(pictures[i], Path.Combine(folder.FullName, names[^1]));
			}
			var start = new ProcessStartInfo("claude") { RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true, WorkingDirectory = folder.FullName };
			foreach (string argument in new[] { "-p", "--tools", "Read", "--allowedTools", "Read", "--strict-mcp-config", "--disable-slash-commands", "--output-format", "text" })
				start.ArgumentList.Add(argument);
			if (model != null)
			{
				start.ArgumentList.Add("--model");
				start.ArgumentList.Add(model);
			}
			using var process = Process.Start(start) ?? throw new IOException("claude can't be started");
			var output = process.StandardOutput.ReadToEndAsync();
			var errors = process.StandardError.ReadToEndAsync();
			await process.StandardInput.WriteAsync($"First read {string.Join(" and ", names)} with the Read tool.\n\n{prompt}");
			process.StandardInput.Close();
			await process.WaitForExitAsync();
			return process.ExitCode == 0 ? await output : throw new IOException($"claude failed: {await errors} {await output}");
		}
		finally
		{
			folder.Delete(true);
		}
	}

	// any server with the chat completions interface, also local ones like Ollama
	static async Task<string> OpenAi(string? model, string prompt, IReadOnlyList<string> pictures)
	{
		string url = Environment.GetEnvironmentVariable("PXBRUSH_URL") ?? "https://api.openai.com/v1";
		string? key = Environment.GetEnvironmentVariable("PXBRUSH_KEY") ?? Environment.GetEnvironmentVariable("OPENAI_API_KEY");
		model ??= Environment.GetEnvironmentVariable("PXBRUSH_MODEL") ?? throw new InvalidDataException("name a model with --model or PXBRUSH_MODEL");

		var content = new JsonArray(new JsonObject { ["type"] = "text", ["text"] = prompt });
		foreach (string picture in pictures)
			content.Add((JsonNode)new JsonObject
			{
				["type"] = "image_url",
				["image_url"] = new JsonObject { ["url"] = "data:image/png;base64," + Convert.ToBase64String(await File.ReadAllBytesAsync(picture)) },
			});
		var body = new JsonObject { ["model"] = model, ["messages"] = new JsonArray(new JsonObject { ["role"] = "user", ["content"] = content }) };

		using var client = new HttpClient { Timeout = TimeSpan.FromMinutes(10) };
		using var request = new HttpRequestMessage(HttpMethod.Post, url.TrimEnd('/') + "/chat/completions")
		{
			Content = new StringContent(body.ToJsonString(), Encoding.UTF8, "application/json"),
		};
		if (!string.IsNullOrEmpty(key))
			request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", key);
		using var response = await client.SendAsync(request);
		string answer = await response.Content.ReadAsStringAsync();
		if (!response.IsSuccessStatusCode)
			throw new IOException($"the server answered {(int)response.StatusCode}: {answer[..Math.Min(400, answer.Length)]}");
		return JsonNode.Parse(answer)?["choices"]?[0]?["message"]?["content"]?.GetValue<string>() ?? throw new IOException("the answer has no text");
	}
}
