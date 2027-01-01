"use strict";
// The page asks the game with console.log("fusionxt:<command>"), the game answers
// with gameState(). Names of servers and saved games go into textContent only.
const send = command => console.log("fusionxt:" + command);
const $ = selector => document.querySelector(selector);

function el(tag, props = {}, ...children) {
	const node = document.createElement(tag);
	Object.assign(node, props);
	node.append(...children.filter(child => child !== null));
	return node;
}

const game = { ingame: false, have: [], saves: [], keys: [], modes: [], models: [], maps: [], logos: [], mods: [], servers: new Map(), cvars: {} };
let page = "home";
let tab = "";

// ------------------------------------------------------------------ looks

// line drawings, 24 x 24
const icons = {
	back: "M15 5l-7 7 7 7",
	target: "M12 3v4M12 17v4M3 12h4M17 12h4M12 8a4 4 0 100 8 4 4 0 000-8z",
	newgame: "M7 4l13 8-13 8z",
	load: "M4 6h6l2 2h8v11H4zM12 11v6M9 14l3 3 3-3",
	save: "M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6",
	settings: "M4 7h10M18 7h2M4 17h4M12 17h8M16 4v6M10 14v6",
	multiplayer: "M9 11a3.5 3.5 0 100-7 3.5 3.5 0 000 7zM3 20c0-4 3-6 6-6s6 2 6 6M16 5a3 3 0 010 6M17 14c2.5.5 4 2.5 4 6",
	mods: "M12 3l8 4.5v9L12 21l-8-4.5v-9zM4 7.5l8 4.5 8-4.5M12 12v9",
	display: "M3 5h18v12H3zM9 21h6M12 17v4",
	graphics: "M12 3l2.5 6.5L21 12l-6.5 2.5L12 21l-2.5-6.5L3 12l6.5-2.5z",
	sound: "M4 9h4l5-4v14l-5-4H4zM16 9a4 4 0 010 6M18.5 6.5a8 8 0 010 11",
	keys: "M3 6h18v12H3zM7 10h.5M11 10h.5M15 10h.5M7 14h10",
	mouse: "M12 3a6 6 0 016 6v6a6 6 0 01-12 0V9a6 6 0 016-6zM12 7v4",
	game: "M7 8h10a5 5 0 015 5c0 5-4 6-6 2H8c-2 4-6 3-6-2a5 5 0 015-5zM7 11v4M5 13h4M16 12h.5M18 14h.5",
	join: "M10.5 4a6.5 6.5 0 100 13 6.5 6.5 0 000-13zM15.5 15.5L21 21",
	host: "M4 4h16v7H4zM4 13h16v7H4zM7 7.5h.5M7 16.5h.5",
	player: "M12 12a4 4 0 100-8 4 4 0 000 8zM4 21c0-5 4-7 8-7s8 2 8 7",
};

function icon(name) {
	const ns = "http://www.w3.org/2000/svg";
	const picture = document.createElementNS(ns, "svg");
	picture.setAttribute("viewBox", "0 0 24 24");
	const path = document.createElementNS(ns, "path");
	path.setAttribute("d", icons[name] || "");
	picture.append(path);
	return picture;
}

// what the header of a page says below its title
const about = {
	newgame: "Wähle eine Geschichte", load: "Weiterspielen, wo du warst", save: "Den Stand festhalten",
	settings: "Bild, Ton und Steuerung", multiplayer: "Gemeinsam spielen", mods: "Andere Spiele im selben Programm",
};

function header() {
	const head = $("#head");
	head.hidden = $("#hints").hidden = page === "home";
	document.body.dataset.page = page;
	if (page === "home")
		return;
	head.querySelector(".icon").replaceChildren(icon(page));
	head.querySelector("h3").textContent = t(titles[page]);
	head.querySelector("p").textContent = t(about[page]);
}

// a short slide when the page or the tab changes
function enter() {
	const main = $("#" + page + " main");
	if (!main)
		return;
	main.classList.remove("enter");
	void main.offsetWidth;	// the animation starts again
	main.classList.add("enter");
}

// the sections of a tab, each on a card of its own
function cards(nodes) {
	const result = [];
	let card = null;
	for (const node of nodes) {
		if (node.tagName === "H2") {
			card = el("div", { className: "card" });
			result.push(card);
		}
		if (card)
			card.append(node);
		else
			result.push(node);
	}
	return result;
}

// sliders show how far they are
function fill(input) {
	const min = +input.min || 0, max = +input.max || 100;
	input.style.setProperty("--fill", 100 * (input.value - min) / (max - min || 1) + "%");
}
document.addEventListener("input", event => {
	if (event.target.type === "range")
		fill(event.target);
});

// ------------------------------------------------------------------ dialog

let dialogClose = null;

function dialog(text, buttons, closed) {
	$("#dialog p").textContent = t(text);
	$("#dialog div div").replaceChildren(...buttons.map(([label, action]) => el("button", {
		textContent: t(label),
		onclick: () => { closeDialog(); if (action) action(); },
	})));
	dialogClose = closed || null;
	const back = document.activeElement;
	$("#dialog").hidden = false;
	preview();
	$("#dialog button:last-child").focus();
	$("#dialog").back = back;
}

function closeDialog() {
	if ($("#dialog").hidden)
		return;
	$("#dialog").hidden = true;
	preview();
	const back = $("#dialog").back;
	if (back && back.isConnected)
		back.focus();
}

function difficulty(title, start, training) {
	const buttons = [["Leicht", () => start(1)], ["Normal", () => start(2)], ["Schwer", () => start(3)]];
	if (training)
		buttons.push(["Training", () => send("hazard 2")]);
	buttons.push(["Abbrechen", null]);
	const run = () => dialog(t(title) + "\n" + t("Schwierigkeit wählen"), buttons);
	if (game.ingame)
		dialog("Das laufende Spiel geht verloren.", [["Weiter", run], ["Abbrechen", null]]);
	else
		run();
}

// ------------------------------------------------------------------ controls

const value = name => game.cvars[name] ?? "";
const number = name => parseFloat(value(name)) || 0;

function set(name, v) {
	game.cvars[name] = String(v);
	send("set " + name + " " + v);
}

function row(label, control) {
	return el("div", { className: "row" }, el("label", { textContent: t(label) }), el("div", { className: "control" }, control));
}

// o: cvar, min, max, step, scale (shown = value * scale), unit
function slider(label, o) {
	const scale = o.scale || 1;
	const show = v => o.zero && v === 0 ? t(o.zero) : (Math.round(v * scale * 100) / 100) + (o.unit || "");
	const output = el("output", { textContent: show(number(o.cvar)) });
	const input = el("input", { type: "range", min: o.min, max: o.max, step: o.step, value: number(o.cvar) });
	input.oninput = () => { output.textContent = show(+input.value); set(o.cvar, +input.value); };
	const node = row(label, input);
	if (!o.hue)
		node.lastChild.append(output);
	else
		node.lastChild.classList.add("hue");
	return node;
}

function toggle(label, cvar, on = 1, read = () => number(cvar) !== 0, write = state => set(cvar, state ? on : 0)) {
	const button = el("button", { className: "toggle" });
	const show = state => { button.textContent = t(state ? "Ein" : "Aus"); button.classList.toggle("on", state); };
	button.onclick = () => { const state = !button.classList.contains("on"); show(state); write(state); };
	show(read());
	return row(label, button);
}

// the help at a func_keypad; the server never tells the code on "hard"
function keypadHint() {
	const node = toggle("Gefundenen Code am Tastenfeld anzeigen", "cl_keypad_hint");
	if (number("skill") === 3) {
		const button = node.querySelector("button.toggle");
		button.disabled = true;
		button.classList.remove("on");
		button.textContent = t("Auf Schwer aus");
	}
	return node;
}

// a list to choose from; CEF draws no popups without a window, so it is part of the page
function drop(entries, current, choose) {
	const chosen = entries.find(entry => entry[0] == current);
	const button = el("button", { textContent: chosen ? t(chosen[1]) : t(String(current)) });
	const list = el("ul", { hidden: true });
	const box = el("div", { className: "drop" }, button, list);
	button.onclick = () => {
		if (!list.hidden) {
			list.hidden = true;
			return;
		}
		closeDrops();
		list.hidden = false;
		list.replaceChildren(...entries.map(([v, text]) => el("li", {}, el("button", {
			textContent: t(text),
			onclick: () => { list.hidden = true; button.textContent = t(text); button.focus(); choose(v); },
		}))));
		const at = entries.findIndex(entry => entry[0] == current);
		list.children[Math.max(at, 0)]?.firstChild.focus();
		list.scrollIntoView({ block: "nearest" });
	};
	return box;
}

const closeDrops = () => document.querySelectorAll(".drop ul").forEach(list => list.hidden = true);

function choice(label, cvar, entries, after) {
	return row(label, drop(entries, number(cvar), v => { set(cvar, v); if (after) after(v); }));
}

function text(label, cvar, type = "text", limit = 31) {
	const input = el("input", { type, value: value(cvar), maxLength: limit });
	input.oninput = () => set(cvar, input.value);
	return row(label, input);
}

const head = title => el("h2", { textContent: t(title) });
const action = (label, onclick) => el("button", { textContent: t(label), onclick });
const empty = words => el("div", { className: "empty", textContent: t(words) });

// ------------------------------------------------------------------ settings

let oldMode = null;	// of the video mode, to go back to

function keep(revert) {
	let seconds = 10;
	const question = () => t("Anzeige so behalten?\nZurück in {0} Sekunden", seconds);
	const ask = () => dialog(question(),
		[["Zurück", revert], ["Behalten", null]], revert);
	ask();
	const timer = setInterval(() => {
		if ($("#dialog").hidden) {
			clearInterval(timer);
			return;
		}
		if (--seconds <= 0) {
			clearInterval(timer);
			closeDialog();
			revert();
			return;
		}
		$("#dialog p").textContent = question();
	}, 1000);
}

const levels = [["low", "Niedrig"], ["medium", "Mittel"], ["high", "Hoch"], ["ultra", "Ultra"]];

// the mode of the window as it is, the page is as big as that
function currentMode() {
	const size = innerWidth + "x" + innerHeight;
	const mode = game.modes.find(mode => mode.title.startsWith(size));
	return mode ? mode.id : size;
}

const settings = {
	display: ["Anzeige", () => {
		const windows = [[0, "Fenster"], [1, "Vollbild"], [2, "Randlos"]];
		return [
			head("Bildschirm"),
			row("Auflösung", drop(game.modes.map(mode => [mode.id, mode.title]), currentMode(), id => {
				// back to the size the window has, whatever vid_mode says
				const width = innerWidth, height = innerHeight;
				send("vidmode " + id);
				keep(() => send("vidsize " + width + " " + height));
			})),
			row("Fenstermodus", drop(windows, number("fullscreen"), mode => {
				const before = number("fullscreen");
				set("fullscreen", mode);
				keep(() => { set("fullscreen", before); render(); });
			})),
			toggle("Vertikale Synchronisation", "gl_vsync"),
			slider("Bildraten-Grenze", { cvar: "fps_max", min: 0, max: 240, step: 1, zero: "ohne" }),
			head("Bild"),
			slider("Gamma", { cvar: "gamma", min: 1.8, max: 3, step: 0.05 }),
			slider("Helligkeit", { cvar: "brightness", min: 0, max: 3, step: 0.1 }),
			slider("Größe der Anzeige (HUD)", { cvar: "hud_scale", min: 0, max: 3, step: 0.25, zero: "Auto" }),
		];
	}],
	graphics: ["Grafikqualität", () => {
		const level = Math.round(number("r_quality_level"));
		return [
			head("Stufe"),
			el("div", { className: "buttons" }, ...levels.map(([command, label], i) => {
				const button = action(label, () => { send("quality " + command); load(); });
				button.classList.toggle("toggle", true);
				button.classList.toggle("on", level === i + 1);
				return button;
			})),
			slider("Renderauflösung", { cvar: "r_render_scale", min: 0.5, max: 1, step: 0.05, scale: 100, unit: " %" }),
			head("Licht und Schatten"),
			choice("Schatten", "r_shadows", [[0, "Aus"], [1, "Hart"], [4, "Weich"]]),
			choice("Schattenauflösung", "gl_shadowmap_size", [[512, "Niedrig"], [1024, "Mittel"], [2048, "Hoch"]]),
			choice("Dynamische Lichter", "r_light_budget", [[4, "4"], [8, "8"], [16, "16"], [0, "Unbegrenzt"]]),
			toggle("Sonnenstrahlen", "gl_sunshafts"),
			head("Oberflächen und Bild"),
			toggle("Physikalisch basierte Materialien", "r_lighting_brdf"),
			toggle("Relief-Mapping", "gl_parallax", 2),
			toggle("Überstrahlen (Bloom)", "r_bloom"),
			toggle("Tiefenunschärfe", "r_dof"),
			toggle("Spiegelnde Pfützen", "gl_realtime_puddles"),
		toggle("Umgebungsverdeckung", "r_ssao"),
			head("Gras"),
			toggle("Gras", "r_grass"),
			choice("Sichtweite Gras", "r_grass_fade_dist", [[1024, "Nah"], [2048, "Mittel"], [4096, "Weit"]],
				v => set("r_grass_fade_start", v / 2)),
			toggle("Schatten des Grases", "r_grass_shadows"),
			head("Explosionen"),
			toggle("Neue Explosionseffekte", "r_blast_effects"),
			slider("Größe", { cvar: "r_blast_scale", min: 0.25, max: 2, step: 0.05, scale: 100, unit: " %" }),
			slider("Erschütterung", { cvar: "r_blast_feel", min: 0, max: 1, step: 0.05, scale: 100, unit: " %" }),
			choice("Variante", "r_blast_variant", [[0, "Zufall"], [1, "Feurig"], [2, "Erdig"], [3, "Säule"], [4, "Immer gleich"]]),
			toggle("Blitz", "r_blast_flash"),
			toggle("Druckwelle", "r_blast_wave"),
			toggle("Feuerball", "r_blast_fire"),
			toggle("Glühende Splitter", "r_blast_sparks"),
			toggle("Rauch und Erde", "r_blast_dust"),
			toggle("Staubwelle am Boden", "r_blast_ring"),
			toggle("Fliegende Brocken", "r_blast_chunks"),
			toggle("Unter Wasser", "r_blast_water"),
			toggle("Liegenbleibende Stücke", "sv_blast_debris"),
		];
	}],
	sound: ["Ton", () => [
		head("Lautstärke"),
		slider("Effekte", { cvar: "volume", min: 0, max: 1, step: 0.05, scale: 100, unit: " %" }),
		slider("Musik", { cvar: "MP3Volume", min: 0, max: 1, step: 0.05, scale: 100, unit: " %" }),
		slider("Anzugstimme", { cvar: "suitvolume", min: 0, max: 1, step: 0.05, scale: 100, unit: " %" }),
		head("Weiteres"),
		toggle("Untertitel", "cl_subtitles"),
		toggle("Pfeifen nach Explosionen", "r_blast_ringing"),
		toggle("Raumklang-Effekte", "room_off", 0, () => number("room_off") === 0, on => set("room_off", on ? 0 : 1)),
		toggle("Alpha-Raumklang", "dsp_coeff_table"),
		toggle("Stumm ohne Fokus", "snd_mute_losefocus"),
		toggle("Vibration", "vibration_enable"),
		slider("Stärke der Vibration", { cvar: "vibration_length", min: 0, max: 5, step: 0.25 }),
	]],
	keys: ["Tasten", () => {
		const nodes = [el("div", { className: "buttons" },
			action("Standard wiederherstellen", () => dialog("Alle Tasten auf Standard setzen?",
				[["Ja", () => send("keydefaults")], ["Nein", null]])))];
		for (const key of game.keys) {
			if (key.head !== undefined) {
				nodes.push(head(actionName(key.head, key.head)));
				continue;
			}
			const bind = el("button", { textContent: [key.key, key.other].filter(Boolean).join(" / ") || "—" });
			bind.style.flex = "1";
			bind.onclick = () => { bind.textContent = t("Taste drücken … (Esc bricht ab)"); send("grab " + key.action); };
			const clear = action("✕", () => send("unbind " + key.action));
			clear.title = t("Belegung löschen");
			const node = row(actionName(key.action, key.label), bind);
			node.lastChild.append(clear);
			node.dataset.action = key.action;
			nodes.push(node);
		}
		return nodes;
	}],
	mouse: ["Maus und Gamepad", () => {
		const sign = (label, cvar) => toggle(label, cvar, 1, () => number(cvar) < 0,
			on => set(cvar, on ? -Math.abs(number(cvar) || 1) : Math.abs(number(cvar) || 1)));
		const speed = (label, cvar) => slider(label, { cvar, min: -1, max: 1, step: 0.05, scale: 100, unit: " %" });
		// the sign of the sensitivity turns the axis around
		const axis = (label, cvar, max, step, unit) => {
			const factor = () => number(cvar) < 0 ? -1 : 1;
			const input = el("input", { type: "range", min: 0, max, step, value: Math.abs(number(cvar)) });
			const output = el("output", { textContent: Math.round(input.value * 10) / 10 });
			input.oninput = () => { output.textContent = input.value; set(cvar, factor() * input.value); };
			const sensitivity = row(label, input);
			sensitivity.lastChild.append(output);
			return [sensitivity,
				toggle(t(label) + " " + t("umkehren"), cvar, 1, () => number(cvar) < 0,
					on => set(cvar, (on ? -1 : 1) * (Math.abs(number(cvar)) || unit)))];
		};
		const gyro = (label, cvar) => [...axis(label, cvar, 20, 0.1, 1),
			slider(t(label) + ": " + t("Totzone"), { cvar: cvar + "_deadzone", min: 0, max: 10, step: 0.1 })];
		return [
			head("Maus"),
			slider("Empfindlichkeit", { cvar: "sensitivity", min: 0.5, max: 20, step: 0.5 }),
			sign("Maus umkehren", "m_pitch"),
			toggle("Rohdaten der Maus", "m_rawinput"),
			toggle("Maus glätten", "look_filter"),
			toggle("Fadenkreuz", "crosshair"),
			toggle("Zielhilfe", "sv_aim"),
			toggle("Blick federt zurück", "lookspring"),
			toggle("Seitwärts mit der Maus", "lookstrafe"),
			head("Gamepad"),
			toggle("Gamepad benutzen", "joy_enable"),
			toggle("Bildschirmtastatur", "osk_enable"),
			speed("Seitwärts", "joy_side"),
			speed("Vorwärts", "joy_forward"),
			...axis("Blick hoch und runter", "joy_pitch", 200, 5, 100),
			...axis("Blick links und rechts", "joy_yaw", 200, 5, 100),
			head("Gyroskop des Gamepads"),
			toggle("Mit Bewegung zielen", "joy_gyro_enable"),
			...gyro("Neigen", "joy_gyro_pitch"),
			...gyro("Drehen", "joy_gyro_yaw"),
			...gyro("Kippen", "joy_gyro_roll"),
		];
	}],
	game: ["Spiel", () => [
		head("Hilfen"),
		keypadHint(),
		toggle("HTML in Textfenstern und Servernachricht", "cl_html_text"),
		head("Sicht"),
		toggle("Lebendige Sicht", "cl_viewfeel"),
		slider("Atmung", { cvar: "cl_view_breath", min: 0, max: 2, step: 0.1, scale: 100, unit: " %" }),
		slider("Waffenschwung", { cvar: "cl_view_sway", min: 0, max: 2, step: 0.1, scale: 100, unit: " %" }),
		slider("Abfedern beim Springen", { cvar: "cl_view_jump", min: 0, max: 2, step: 0.1, scale: 100, unit: " %" }),
		toggle("Weiches Ducken", "cl_view_crouch"),
		head("Verbindung"),
		toggle("Dateien von Servern laden", "cl_allowdownload"),
		slider("Befehle je Sekunde", { cvar: "cl_cmdrate", min: 20, max: 100, step: 1 }),
		slider("Updates je Sekunde", { cvar: "cl_updaterate", min: 20, max: 100, step: 1 }),
		slider("Netzrate", { cvar: "rate", min: 5000, max: 100000, step: 2500 }),
		head("Menü"),
		row("Menü aus HTML", action("Zum alten Menü wechseln", () => dialog(
			"Zum alten Menü wechseln?\nZurück mit \"ui_html 1\" in der Konsole.", [["Ja", () => set("ui_html", 0)], ["Nein", null]]))),
		head("Sprache"),
		row("Textsprache", drop([["german", "Deutsch"], ["english", "English"]], value("ui_language"),
			chosen => { set("ui_language", chosen); set("ui_html_language", "auto"); })),
		row("Sprachausgabe", drop([["", "Wie der Text"], ["german", "Deutsch"], ["english", "English"]], value("ui_voice_language"),
			chosen => set("ui_voice_language", chosen))),
		empty("Die Sprache im Spiel wechselt nach einem Neustart."),
	]],
};

// GoldSrc colors of the spray logo
const logoColors = [["255 180 24", "Orange"], ["225 180 24", "Gelb"], ["0 60 255", "Blau"], ["0 167 255", "Eisblau"],
	["0 167 0", "Grün"], ["255 43 0", "Rot"], ["123 73 0", "Braun"], ["100 100 100", "Grau"], ["255 255 255", "Weiß"]];

function logoRows() {
	if (!game.logos.length)
		return [];
	const name = value("cl_logofile");
	const logo = game.logos.find(logo => logo.name === name);
	const apply = (file, color = "") => {
		game.cvars.cl_logofile = file;
		if (color)
			game.cvars.cl_logocolor = color;
		send(("logo " + file + " " + color).trim());
		render();
	};
	const color = value("cl_logocolor");
	return [
		head("Sprühlogo"),
		row("Bild", drop(game.logos.map(logo => [logo.name, logo.name]), name, file => apply(file))),
		logo && logo.colorable ? row("Farbe", drop(logoColors, logoColors.some(c => c[0] === color) ? color : "Eigene",
			chosen => apply(name, chosen))) : null,
	].filter(Boolean);
}

const playerTab = () => [
	head("Spieler"),
	text("Name", "name"),
	row("Figur", drop(game.models.map(model => [model.name, model.name]), value("model"), name => set("model", name))),
	slider("Farbe oben", { cvar: "topcolor", min: 0, max: 255, step: 1, hue: true }),
	slider("Farbe unten", { cvar: "bottomcolor", min: 0, max: 255, step: 1, hue: true }),
	toggle("Detaillierte Figuren", "cl_himodels"),
	...logoRows(),
	head("Sprechen"),
	toggle("Sprachchat", "voice_modenable"),
	slider("Mikrofon", { cvar: "voice_transmit_scale", min: 0.5, max: 2, step: 0.1 }),
	slider("Andere Spieler", { cvar: "voice_scale", min: 0.5, max: 2, step: 0.1 }),
];

// the cvars a tab shows are asked for when it opens
const wanted = {
	display: "vid_mode fullscreen gl_vsync fps_max gamma brightness hud_scale",
	graphics: "r_quality_level r_render_scale r_shadows gl_shadowmap_size r_light_budget r_grass_fade_dist r_lighting_brdf "
		+ "gl_parallax r_bloom r_dof r_ssao gl_sunshafts gl_realtime_puddles r_grass r_grass_shadows r_blast_effects r_blast_scale "
		+ "r_blast_feel r_blast_variant r_blast_flash r_blast_wave r_blast_fire r_blast_sparks r_blast_dust r_blast_ring "
		+ "r_blast_chunks r_blast_water sv_blast_debris",
	sound: "volume MP3Volume suitvolume cl_subtitles r_blast_ringing room_off dsp_coeff_table snd_mute_losefocus vibration_enable vibration_length",
	mouse: "sensitivity m_pitch m_rawinput look_filter crosshair sv_aim lookspring lookstrafe joy_enable osk_enable joy_side joy_forward joy_pitch joy_yaw "
		+ "joy_gyro_enable joy_gyro_pitch joy_gyro_yaw joy_gyro_roll joy_gyro_pitch_deadzone joy_gyro_yaw_deadzone joy_gyro_roll_deadzone",
	game: "cl_keypad_hint cl_html_text cl_viewfeel cl_view_breath cl_view_sway cl_view_jump cl_view_crouch skill cl_allowdownload cl_cmdrate cl_updaterate rate ui_html_language ui_language ui_voice_language",
	player: "name model topcolor bottomcolor cl_himodels voice_modenable voice_transmit_scale voice_scale cl_logofile cl_logocolor",
	host: "hostname maxplayers sv_password",
	join: "password",
};

// ------------------------------------------------------------------ multiplayer

let where = "lan";
const host = { map: "", players: 8, mode: 0 };

function join(server) {
	const go = () => send("connect " + server.address + " " + server.protocol);
	if (!server.password) {
		go();
		return;
	}
	const input = el("input", { type: "password", maxLength: 16 });
	input.oninput = () => set("password", input.value);
	dialog(t("Kennwort für {0}", server.name || server.address), [["Verbinden", go], ["Abbrechen", null]]);
	$("#dialog p").append(input);
	input.focus();
}

function refresh(place) {
	where = place;
	game.servers.clear();
	send("servers " + place);
	render();
}

const multiplayer = {
	join: ["Spiel suchen", () => {
		const servers = [...game.servers.values()].sort((a, b) => b.players - a.players || a.ping - b.ping);
		return [
			el("div", { className: "buttons" },
				action("Lokales Netz", () => refresh("lan")), action("Internet", () => refresh("internet"))),
			head(where === "lan" ? "Server im lokalen Netz" : "Server im Internet"),
			...(servers.length ? servers.map(server => {
				const button = el("button", { className: "item", onclick: () => join(server) },
					el("span", { className: "grow", textContent: (server.password ? "🔒 " : "") + server.name }),
					el("span", { textContent: server.map }),
					el("span", { textContent: server.players + " / " + server.max }),
					el("span", { textContent: server.ping + " ms" }));
				button.dataset.address = server.address;
				return button;
			}) : [empty("Noch keine Antwort. „Lokales Netz“ oder „Internet“ sucht.")]),
		];
	}],
	host: ["Spiel eröffnen", () => {
		const maps = game.maps.map(map => [map.name, map.title === map.name ? map.name : map.name + " – " + map.title]);
		if (!host.map && maps.length)
			host.map = maps[0][0];
		return [
			head("Server"),
			row("Karte", drop(maps, host.map, map => host.map = map)),
			row("Spielart", drop([[0, "Jeder gegen jeden"], [1, "Mannschaften"], [2, "Gemeinsam (Koop)"]], host.mode, mode => host.mode = mode)),
			row("Spieler", drop([2, 4, 8, 12, 16, 24, 32].map(n => [n, String(n)]), host.players, n => host.players = n)),
			text("Servername", "hostname", "text", 63),
			text("Kennwort (leer: ohne)", "sv_password", "password", 16),
			el("div", { className: "buttons" }, action("Starten", () => {
				if (host.map)
					send("host " + host.map + " " + host.players + " " + host.mode);
			})),
		];
	}],
	player: ["Spieler", playerTab],
};

// ------------------------------------------------------------------ player model

let yaw = 180;
let shownPreview = "off";
let shownLogo = "off";

// tells the game where to draw the model; it is drawn over the page, so not under a question
function preview() {
	const box = $("#preview");
	const wanted = page === "multiplayer" && tab === "player";
	box.hidden = !wanted;
	$("#multiplayer").classList.toggle("figure", wanted);
	const logo = $("#logo");
	logo.hidden = !wanted || !game.logos.length;
	let spot = "off";
	if (!logo.hidden && $("#dialog").hidden) {
		const r = logo.getBoundingClientRect();
		spot = [r.x + 4, r.y + 4, r.width - 8, r.height - 8].map(Math.round).join(" ");
	}
	if (spot !== shownLogo)
		send("logopreview " + spot);
	shownLogo = spot;
	let next = "off";
	if (wanted && $("#dialog").hidden) {
		const r = box.getBoundingClientRect();
		next = [r.x + 4, r.y + 4, r.width - 8, r.height - 8, yaw].map(Math.round).join(" ");
	}
	if (next !== shownPreview)
		send("preview " + next);
	shownPreview = next;
}

function turn(degrees) {
	yaw = (yaw + degrees + 360) % 360;
	preview();
}

// only moves with the button down arrive here, no pointerdown: the game sends the position first
let dragged = null;	// where the pointer was
$("#preview").onpointermove = event => {
	const down = event.buttons & 1;
	if (down && dragged !== null)
		turn(event.clientX - dragged);
	dragged = down ? event.clientX : null;
};
$("#preview").onkeydown = event => {
	const step = { ArrowLeft: -15, ArrowRight: 15 }[event.key];
	if (!step)
		return;
	event.preventDefault();
	event.stopPropagation();	// left and right turn the figure, up and down leave it
	turn(step);
};

// ------------------------------------------------------------------ saved games

// the engine writes "03:30 Dec31 2026"
function saveDate(text) {
	const parts = /^(\d\d:\d\d) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) ?(\d+) (\d{4})$/.exec(text);
	if (!parts || language !== "german")
		return text;
	const month = "JanFebMarAprMayJunJulAugSepOctNovDec".indexOf(parts[2]) / 3 + 1;
	return `${parts[3].padStart(2, "0")}.${String(month).padStart(2, "0")}.${parts[4]} ${parts[1]}`;
}

function saveItem(save, saving) {
	const picture = el("img", {});
	if (save.picture)
		picture.src = "../../save/" + save.name + ".bmp?" + Date.now();
	const title = (save.type === "quick" ? t("Schnellspeicher") + ": " : save.type === "autosave" ? t("Automatisch") + ": " : "") + save.title;
	const open = el("button", { className: "item" }, picture,
		el("span", { className: "grow" }, el("span", { textContent: title }), el("small", { textContent: save.name })),
		el("span", {}, el("span", { textContent: saveDate(save.date) }), el("small", { textContent: save.played })));
	open.onclick = () => {
		if (saving)
			dialog("Diesen Spielstand überschreiben?", [["Ja", () => send("save " + save.name)], ["Nein", null]]);
		else
			send("load " + save.name);
	};
	const remove = action("✕", () => dialog(t("Spielstand \"{0}\" löschen?", save.name),
		[["Löschen", () => send("delete " + save.name)], ["Behalten", null]]));
	remove.title = t("Löschen");
	return el("div", { className: "line" }, open, remove);
}

// ------------------------------------------------------------------ pages

const titles = { home: "", newgame: "Neues Spiel", load: "Laden", save: "Speichern", settings: "Einstellungen", multiplayer: "Mehrspieler", mods: "Mods" };

function modItem(mod) {
	// the icon the game brings; without one the space stays empty
	const icon = el("img", { className: "icon", src: "../../../" + mod.dir + "/game.ico" });
	icon.onerror = () => icon.style.visibility = "hidden";
	const item = el("button", { className: "item" }, icon,
		el("span", { className: "grow" }, el("span", { textContent: mod.title }), el("small", { textContent: mod.dir })),
		el("span", { textContent: mod.active ? t("läuft") : mod.missing ? t("keine 64-Bit-Bibliotheken") : mod.version }));
	item.disabled = !!(mod.active || mod.missing);
	item.onclick = () => dialog(t("Zu \"{0}\" wechseln?\nDas laufende Spiel geht verloren.", mod.title),
		[["Wechseln", () => send("game " + mod.dir)], ["Bleiben", null]]);
	return item;
}

function backButton() {
	const button = action("Zurück", () => show("home"));
	button.prepend(icon("back"));
	button.classList.add("back");
	return button;
}

function sidebar(tabs) {
	const nav = $("#" + page + " nav");
	nav.replaceChildren(...Object.entries(tabs).map(([name, entry]) => {
		const button = action(entry[0], () => openTab(name));
		button.prepend(icon(name));
		button.classList.toggle("on", name === tab);
		button.dataset.tab = name;
		return button;
	}), backButton());
}

function render() {
	preview();
	// their buttons are part of the page
	if (page === "home" || page === "newgame")
		return;

	// the focus stays where it was
	const focused = document.activeElement;
	const all = [...$("#" + page).querySelectorAll("main button, main input, nav button")];
	const at = all.indexOf(focused);
	const main = $("#" + page + " main");
	const scroll = main.scrollTop;

	if (page === "mods") {
		sidebar({});
		main.replaceChildren(...game.mods.map(modItem));
	} else if (page === "load" || page === "save") {
		sidebar({});
		const items = game.saves.map(save => saveItem(save, page === "save"));
		if (page === "save")
			items.unshift(el("button", { className: "item", textContent: "+ Neuer Spielstand", onclick: () => send("save new") }));
		main.replaceChildren(...(items.length ? items : [empty("Keine Spielstände.")]));
	} else {
		const tabs = page === "settings" ? settings : multiplayer;
		sidebar(tabs);
		main.replaceChildren(...cards(tabs[tab][1]()));
		main.querySelectorAll("input[type=range]").forEach(fill);
	}

	main.scrollTop = scroll;
	if (at >= 0) {
		const now = [...$("#" + page).querySelectorAll("main button, main input, nav button")];
		now[Math.min(at, now.length - 1)]?.focus();
	}
}

function load() {
	if (wanted[tab])
		send("cvars " + wanted[tab]);
}

function openTab(name) {
	tab = name;
	if (name === "display")
		send("modes");
	if (name === "keys")
		send("keys");
	if (name === "player") {
		send("models");
		send("logos");
	}
	if (name === "host")
		send("maps");
	if (name === "graphics")
		send("quality check");
	load();
	$("#" + page + " main").scrollTop = 0;
	render();
	enter();
	if (name === "join" && !game.servers.size)
		refresh("lan");
}

function show(name) {
	// without any story there is nothing to choose: the start map of the game
	if (name === "newgame" && !document.querySelector("[data-map]:not([hidden])")) {
		difficulty("Neues Spiel", skill => send("newgame " + skill), game.have.includes("t0a0"));
		return;
	}
	if (page === "settings" || page === "multiplayer")
		send("apply");
	closeDialog();
	page = name;
	for (const section of document.querySelectorAll(".page"))
		section.hidden = section.id !== name;
	header();
	document.activeElement?.blur();

	if (name === "load" || name === "save")
		send("saves");
	if (name === "settings")
		openTab("display");
	else if (name === "multiplayer")
		openTab("join");
	else {
		render();
		enter();
	}
}

// ------------------------------------------------------------------ language

// the words of the page itself, German as written
const fixed = [];
for (const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT); walk.nextNode();) {
	const node = walk.currentNode;
	if (node.data.trim() && node.parentNode.tagName !== "SCRIPT")
		fixed.push([node, node.data]);
}
const previewTitle = $("#preview").title;

function setLanguage(name) {
	language = name;
	document.documentElement.lang = name === "german" ? "de" : "en";
	for (const [node, german] of fixed)
		node.data = t(german.trim());
	$("#preview").title = t(previewTitle);
	header();
}

// ------------------------------------------------------------------ the game

function gameState(state) {
	if ("open" in state) {
		closeDialog();
		if (page !== "home")
			show("home");
	}
	if ("ingame" in state) {
		game.ingame = state.ingame;
		$("#resume").hidden = !state.ingame;
		$("#savegame").hidden = !state.ingame;
	}

	let changed = false;
	if ("language" in state) {
		setLanguage(state.language);
		changed = true;
	}
	for (const name of ["have", "saves", "keys", "modes", "models", "maps", "logos", "mods"]) {
		if (name in state) {
			game[name] = state.first ? state[name] : game[name].concat(state[name]);
			changed = true;
		}
	}
	if ("have" in state) {
		const have = game.have.map(map => map.name ?? map);
		game.have = have;
		for (const tile of document.querySelectorAll("[data-map]"))
			tile.hidden = !have.includes(tile.dataset.map);
		$("#training").hidden = !have.includes("t0a0");
	}
	if ("cvars" in state) {
		for (const cvar of state.cvars)
			game.cvars[cvar.name] = cvar.value;
		changed = true;
	}
	if ("server" in state) {
		game.servers.set(state.server.address, state.server);
		changed = page === "multiplayer" && tab === "join";
	}
	if ("grabbed" in state)
		changed = true;
	if ("mods" in state)
		$("#modsbutton").hidden = game.mods.length < 2;
	// lists which are still coming must not close an open list or take a text field away
	if (changed && !document.querySelector(".drop ul:not([hidden])") && document.activeElement?.type !== "text" && document.activeElement?.type !== "password")
		render();
}

for (const button of document.querySelectorAll("[data-icon]"))
	button.prepend(icon(button.dataset.icon));

for (const tile of document.querySelectorAll("[data-map]")) {
	const url = "stories/" + tile.dataset.map + ".jpg";
	const picture = new Image();
	picture.onload = () => tile.style.backgroundImage = "linear-gradient(#0000 35%,#000d),url(" + url + ")";
	picture.src = url;
	tile.onclick = () => difficulty(tile.firstChild.textContent.trim(), skill => send("play " + skill + " " + tile.dataset.map));
}
$("#training").onclick = () => send("hazard 2");
$("#resume").onclick = () => send("resume");
$("#quit").onclick = () => dialog("Spiel beenden?", [["Beenden", () => send("quit")], ["Bleiben", null]]);
for (const button of document.querySelectorAll("[data-page]"))
	button.onclick = () => show(button.dataset.page);
// a new video mode
addEventListener("resize", () => render());
send("mods");
send("have t0a0 " + [...document.querySelectorAll("[data-map]")].map(tile => tile.dataset.map).join(" "));

// text fields need the text input of the game
document.addEventListener("focusin", event => {
	if (event.target.type === "text" || event.target.type === "password")
		send("text 1");
});
document.addEventListener("focusout", event => {
	if (event.target.type === "text" || event.target.type === "password")
		send("text 0");
});
document.addEventListener("click", event => {
	if (!event.target.closest(".drop"))
		closeDrops();
});

// ------------------------------------------------------------------ keys and gamepad

function back() {
	const open = document.querySelector(".drop ul:not([hidden])");
	if (open) {
		open.hidden = true;
		open.previousSibling.focus();
	} else if (!$("#dialog").hidden) {
		const closed = dialogClose;
		closeDialog();
		if (closed)
			closed();
	} else if (page !== "home") {
		show("home");
	} else if (game.ingame) {
		send("resume");
	}
}

// arrows (and the pad of a gamepad) move the focus to the next control that way
document.addEventListener("keydown", event => {
	if (event.key === "Escape") {
		event.preventDefault();
		back();
		return;
	}
	const way = { ArrowUp: [0, -1], ArrowDown: [0, 1], ArrowLeft: [-1, 0], ArrowRight: [1, 0] }[event.key];
	if (!way)
		return;
	const from = document.activeElement;
	// sliders and text fields take left and right themselves
	if (way[0] && from?.tagName === "INPUT")
		return;
	event.preventDefault();

	const scope = document.querySelector(".drop ul:not([hidden])") || (!$("#dialog").hidden && $("#dialog")) || $("#" + page);
	const all = [...scope.querySelectorAll("button, input")].filter(node => node.offsetParent && !node.disabled);
	if (!all.includes(from)) {
		all[0]?.focus();
		return;
	}
	const middle = node => {
		const box = node.getBoundingClientRect();
		return [box.x + box.width / 2, box.y + box.height / 2];
	};
	const [x, y] = middle(from);
	let best = null, score = Infinity;
	for (const node of all) {
		const [bx, by] = middle(node);
		const along = (bx - x) * way[0] + (by - y) * way[1];
		const across = Math.abs((bx - x) * way[1]) + Math.abs((by - y) * way[0]);
		if (node !== from && along > 1 && along + across * 3 < score) {
			best = node;
			score = along + across * 3;
		}
	}
	best?.focus();
});
