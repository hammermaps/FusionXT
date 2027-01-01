#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Dialogues for game_dialogue: written by a local LLM (LM Studio), spoken by
a local speech model (Chatterbox) with voices taken from the game's sounds.

The generated audio imitates the voices of real speakers of the games: keep it
for yourself unless you have the right to pass it on.

  voice_dialogue.py learn                     # store the voices of the game
  voice_dialogue.py learn hans a.wav b.wav    # an own one
  voice_dialogue.py write  talk.json "The team finds the loading hall empty"
  voice_dialogue.py speak  talk.json --install

See documentation/docs/eng/tools/voice_dialogue.md.
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request
import wave

# pxvoice carries a copy of this script, then the project folder comes from outside
ROOT = os.environ.get("FUSIONXT_ROOT") or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOME = os.path.expanduser(os.environ.get("FUSIONXT_VOICE_HOME", "~/.local/share/fusionxt-voice"))
os.environ.setdefault("HF_HOME", os.path.join(HOME, "models"))	# the speech model stays with its runtime
SOUNDS = os.path.join(ROOT, "mod", "fusionxt", "sound")
# where the samples come from: our game folder and Half-Life beside it
SOURCES = [SOUNDS, os.path.join(ROOT, "mod", "valve", "sound")]
LLM_URL = os.environ.get("LLM_URL", "http://127.0.0.1:41741/v1")

# voice: (name shown, folder below sound/)
VOICES = {
	"grunt": ("Soldat (Opposing Force)", "fgrunt"),
	"hgrunt": ("Soldat (Half-Life)", "hgrunt"),
	"barney": ("Wachmann", "barney"),
	"otis": ("Otis", "otis"),
	"scientist": ("Wissenschaftler", "scientist"),
	"barniel": ("Barniel", "barniel"),
	"kate": ("Kate", "kate"),
	"keller": ("Keller", "keller"),
	"gman": ("G-Man", "gman"),
}
# screams and noises are no speech
NOT_SPEECH = re.compile(r"(die|death|pain|wound|breath|cough|scream|hurt|idle|sneez|sniff|heal|shoot|fire\d)", re.I)


def fail(text):
	sys.exit("error: " + text)


def voice_file(name):
	return os.path.join(HOME, "voices", name + ".wav")


def ffmpeg():
	found = shutil.which("ffmpeg")
	if found:
		return found
	try:
		import imageio_ffmpeg
		return imageio_ffmpeg.get_ffmpeg_exe()
	except ImportError:
		fail("ffmpeg is missing")


def runtime_python():
	"""the interpreter with the speech packages: set up by pxvoice, or a venv"""
	for parts in (("python", "bin", "python3"), ("python", "python.exe"), ("venv", "bin", "python"), ("venv", "Scripts", "python.exe")):
		if os.path.exists(os.path.join(HOME, *parts)):
			return os.path.join(HOME, *parts)
	return None


def german_sources():
	"""the sound folders of the German games, voices ending on _de come from there"""
	found = []
	games = [os.environ.get("HALF_LIFE_DIR", ""), "~/.steam/steam/steamapps/common/Half-Life",
		"~/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Half-Life",
		"C:/Program Files (x86)/Steam/steamapps/common/Half-Life"]
	for game in games:
		if game and os.path.isdir(os.path.expanduser(game)):
			found = glob.glob(os.path.join(os.path.expanduser(game), "*_german", "sound"))
			break
	return found


def voice_clips(folder, german=False):
	clips = []
	for source in german_sources() if german else SOURCES:
		# converted games have Ogg Vorbis
		clips += glob.glob(os.path.join(source, folder, "*.wav")) + glob.glob(os.path.join(source, folder, "*.ogg"))
	return clips


def voice_folder(name):
	"""(folder, german) of a voice of the game, None for an own one"""
	german = name.endswith("_de")
	base = name[:-3] if german else name
	return (VOICES[base][1], german) if base in VOICES else None


def voice_for_language(name, lang):
	"""the German recordings for German lines, if the game has a full set of them"""
	if lang == "de" and voice_folder(name) and not name.endswith("_de"):
		if os.path.exists(profile_file(name + "_de")):
			return name + "_de"
		folder = VOICES[name][1]
		# the German soldiers of Half-Life are a few robot lines: not by itself
		if 2 * len(voice_clips(folder, True)) > max(1, len(voice_clips(folder))):
			return name + "_de"
	return name


def profile_file(name):
	"""the learned voice: what the model needs, without the recordings"""
	return os.path.join(HOME, "voices", name + ".voice")


def join_clips(clips, target, seconds=25.0, tmp_clips=None):
	"""one sample of the clips, the longest first; all usable ones go to tmp_clips"""
	with tempfile.TemporaryDirectory() as tmp:
		parts, total = [], 0.0
		# whole phrases tell more about a voice than words
		for i, clip in enumerate(sorted(clips, key=os.path.getsize, reverse=True)):
			part = os.path.join(tmp, "%04d.wav" % i)
			if subprocess.run([ffmpeg(), "-nostdin", "-v", "error", "-y", "-i", clip, "-ac", "1", "-ar", "24000", part]).returncode:
				continue
			with wave.open(part) as w:
				length = w.getnframes() / w.getframerate()
			if length > 8.0 and len(clips) > 3:	# very long files of the games are scenes with noises
				continue
			if tmp_clips is not None:
				import librosa
				tmp_clips.append(librosa.load(part, sr=16000)[0])
			if total < seconds:
				parts.append(part)
				total += length
		if not parts:
			fail("none of the files can be used")
		listing = os.path.join(tmp, "list.txt")
		with open(listing, "w") as f:
			f.writelines("file '%s'\n" % p for p in parts)
		os.makedirs(os.path.dirname(target), exist_ok=True)
		subprocess.run([ffmpeg(), "-nostdin", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", listing, target], check=True)


def game_clips(name):
	if not voice_folder(name):
		fail("unknown voice '%s': known are %s (and _de), others are learned from files" % (name, ", ".join(VOICES)))
	folder, german = voice_folder(name)
	clips = [c for c in sorted(set(voice_clips(folder, german))) if not NOT_SPEECH.search(os.path.basename(c))]
	if not clips:
		fail("no sounds in the folder sound/" + folder)
	return clips


def build_voice(name):
	"""a sample to listen to"""
	if not os.path.exists(voice_file(name)):
		join_clips(game_clips(name), voice_file(name))
	return voice_file(name)


def llm(url, path, body=None):
	headers = {"Content-Type": "application/json"}
	# if LM Studio asks for a token: from the environment or the file
	token = os.environ.get("LM_API_TOKEN", "")
	if not token and os.path.exists(os.path.join(HOME, "token")):
		with open(os.path.join(HOME, "token")) as f:
			token = f.read().strip()
	if token:
		headers["Authorization"] = "Bearer " + token
	request = urllib.request.Request(url + path, data=json.dumps(body).encode() if body else None, headers=headers)
	try:
		with urllib.request.urlopen(request, timeout=900) as reply:
			return json.load(reply)
	except urllib.error.HTTPError as error:
		if error.code == 401:
			fail("LM Studio wants an API token: create one there (Developer, Server Settings) and put it into %s "
				"or LM_API_TOKEN, or switch authentication off." % os.path.join(HOME, "token"))
		fail("LM Studio: %s %s" % (error, error.read().decode(errors="replace")[:500]))
	except OSError as error:
		fail("no LLM at %s (%s). Start the server in LM Studio or with 'lms server start', or set --url." % (url, error))


def write(args):
	model = args.model
	if not model:
		models = [m["id"] for m in llm(args.url, "/models")["data"] if "embed" not in m["id"]]
		if not models:
			fail("LM Studio has no model")
		model = next((m for m in models if "qwen" in m.lower()), models[0])
	speakers = dict(s.split("=", 1) if "=" in s else (s, "grunt") for s in args.speakers.split(","))
	language = {"de": "German", "en": "English"}.get(args.lang, args.lang)
	schema = {"type": "object", "required": ["lines"], "properties": {"lines": {"type": "array", "minItems": 1,
		"maxItems": args.lines, "items": {"type": "object", "required": ["speaker", "text"], "properties": {
		"speaker": {"type": "string", "enum": list(speakers)}, "text": {"type": "string"}}}}}}
	system = ("You write short radio-style game dialogue for a squad of soldiers. Answer in %s. Every line is one or "
		"two short sentences that can be spoken aloud: no stage directions, no emojis, no abbreviations. "
		"Write numbers as words. Speakers: %s. At most %d lines." % (language, ", ".join(speakers), args.lines))
	reply = llm(args.url, "/chat/completions", {"model": model, "temperature": 0.8,
		"messages": [{"role": "system", "content": system}, {"role": "user", "content": args.scene}],
		"response_format": {"type": "json_schema", "json_schema": {"name": "dialogue", "strict": True, "schema": schema}}})
	text = reply["choices"][0]["message"].get("content") or ""
	found = re.search(r"\{.*\}", re.sub(r"<think>.*?</think>", "", text, flags=re.S), re.S)
	if not found:
		fail("the model gave no JSON:\n" + text[:500])
	lines = [{"speaker": l["speaker"], "text": l["text"].strip()} for l in json.loads(found.group(0))["lines"]
		if l.get("speaker") in speakers and l.get("text", "").strip()]
	if not lines:
		fail("the model gave no lines")
	name = args.id or os.path.splitext(os.path.basename(args.file))[0]
	data = json.load(open(args.file, encoding="utf-8")) if os.path.exists(args.file) else {"speakers": {}, "dialogues": {}}
	for speaker in speakers:
		data["speakers"].setdefault(speaker, {"name": speaker.capitalize(), "radio": speaker == args.radio})
	data["dialogues"][name] = {"lines": lines}
	save(args.file, data)
	for line in lines:
		print("%s: %s" % (line["speaker"], line["text"]))
	# the voices are remembered beside the dialogue file, the game does not read them
	voices = load_voices(args.file)
	voices.update(speakers)
	save(voices_path(args.file), voices)
	print("\n%s (dialogue '%s'): read it, change what you like, then 'speak'." % (args.file, name))


def voices_path(path):
	return os.path.splitext(path)[0] + ".voices.json"


def load_voices(path):
	return json.load(open(voices_path(path), encoding="utf-8")) if os.path.exists(voices_path(path)) else {}


def save(path, data):
	with open(path, "w", encoding="utf-8") as f:
		json.dump(data, f, ensure_ascii=False, indent="\t")
		f.write("\n")


class Speaker:
	"""the speech model, loaded once"""

	def __init__(self, device):
		import torch
		from chatterbox.mtl_tts import ChatterboxMultilingualTTS
		if device == "auto":
			# leaves the graphics card alone if something else fills it
			device = "cuda" if torch.cuda.is_available() and torch.cuda.mem_get_info()[0] > 5 * 1024 ** 3 else "cpu"
		if device == "cpu":
			load = torch.load
			torch.load = lambda *a, **k: load(*a, **dict(k, map_location="cpu"))
		self.device = device
		self.model = ChatterboxMultilingualTTS.from_pretrained(device=torch.device(device))

	def learn(self, name, files=None):
		"""the profile of a voice from all its recordings, stored for later"""
		import torch
		if not re.match(r"^[a-z0-9_]+$", name):
			fail("a voice name has only a-z, 0-9 and _")
		clips = []
		join_clips(files or game_clips(name), voice_file(name), tmp_clips=clips)
		self.model.prepare_conditionals(voice_file(name))
		# who speaks: the mean over every recording, not only over the sample
		embed = torch.from_numpy(self.model.ve.embeds_from_wavs(clips, sample_rate=16000)).mean(axis=0, keepdim=True)
		self.model.conds.t3.speaker_emb = embed.to(self.model.device)
		self.model.conds.save(profile_file(name))
		return len(clips)

	def likeness(self, one, other):
		"""how much two recordings sound like the same speaker (cosine), their lengths and pitch"""
		import librosa
		import numpy
		result = {}
		embeds = []
		for key, path in (("original", one), ("spoken", other)):
			audio = librosa.load(path, sr=16000)[0]
			embed = self.model.ve.embeds_from_wavs([audio], sample_rate=16000).mean(axis=0)
			embeds.append(embed / numpy.linalg.norm(embed))
			pitch = librosa.yin(audio, fmin=60, fmax=400, sr=16000)
			loud = librosa.feature.rms(y=audio)[0][:len(pitch)]
			result[key] = {"seconds": round(len(audio) / 16000, 1), "pitch": int(numpy.median(pitch[:len(loud)][loud > loud.mean()]))}
		result["likeness"] = round(float(numpy.dot(*embeds)), 2)
		return result

	def record(self, text, sample, target, lang, radio, exaggeration=0.5, cfg=0.5, seed=1, rate=22050, strength=0.5, pitch=1.0):
		"""writes "target" (.wav or .ogg); pitch below 1 makes a deeper, inhuman voice"""
		final, target = target, os.path.splitext(target)[0] + ".wav"
		"""writes the game sound, returns its length in seconds"""
		import soundfile
		import torch
		torch.manual_seed(seed)
		if sample.endswith(".voice"):
			from chatterbox.mtl_tts import Conditionals
			self.model.conds = Conditionals.load(sample, map_location="cpu").to(self.model.device)
			sample = None
		audio = self.model.generate(text, language_id=lang, audio_prompt_path=sample,
			exaggeration=exaggeration, cfg_weight=cfg)
		raw = target + ".raw.wav"
		soundfile.write(raw, audio.squeeze(0).cpu().numpy(), self.model.sr)
		# first the clean voice, the radio comes over it afterwards and can be redone
		clean = clean_file(target) if radio else target
		os.makedirs(os.path.dirname(clean), exist_ok=True)
		subprocess.run([ffmpeg(), "-nostdin", "-v", "error", "-y", "-i", raw, "-af",
			"silenceremove=start_periods=1:start_threshold=-45dB," + pitch_filter(pitch, rate) + "loudnorm=I=-16:TP=-1.5",
			"-ac", "1", "-ar", str(rate),
			"-c:a", "pcm_s16le", clean], check=True)
		os.remove(raw)
		if radio:
			radio_effect(clean, target, strength)
		with wave.open(target) as w:
			seconds = round(w.getnframes() / w.getframerate(), 2)
		if final.endswith(".ogg"):
			subprocess.run([ffmpeg(), "-nostdin", "-v", "error", "-y", "-i", target, "-c:a", "libvorbis", "-q:a", "5", final], check=True)
			os.remove(target)
		return seconds


def pitch_filter(pitch, rate):
	"""ffmpeg filters for another pitch at the same speed"""
	if pitch == 1.0:
		return ""
	return "aresample=%d,asetrate=%d,aresample=%d,atempo=%.3f," % (rate, int(rate * pitch), rate, 1.0 / pitch)


def clean_file(target):
	return os.path.join(os.path.dirname(target), "clean", os.path.basename(target))


def radio_effect(source, target, strength=0.5):
	"""a clean line as a transmission: the key opens, a narrow noisy voice, the end tone"""
	import numpy
	import soundfile
	from scipy import signal

	voice, rate = soundfile.read(source, dtype="float64", always_2d=True)
	voice = voice.mean(axis=1)
	strength = min(max(strength, 0.0), 1.0)
	random = numpy.random.default_rng(1)
	band = signal.butter(4, [350 + 250 * strength, 3400 - 800 * strength], "bandpass", fs=rate, output="sos")

	def noise(seconds, level):
		return signal.sosfilt(band, random.standard_normal(round(seconds * rate))) * level

	def tone(hertz, seconds, level=0.22):
		part = numpy.sin(2 * numpy.pi * hertz * numpy.arange(int(seconds * rate)) / rate) * level
		fade = int(0.004 * rate)
		part[:fade] *= numpy.linspace(0, 1, fade)
		part[-fade:] *= numpy.linspace(1, 0, fade)
		return part

	def burst(seconds, level):
		part = noise(seconds, level)
		return part * numpy.linspace(1.0, 0.3, len(part))

	voice = signal.sosfilt(band, voice)
	voice /= max(numpy.abs(voice).max(), 1e-6)
	drive = 1.5 + 4.5 * strength	# overdriven like a small transmitter
	voice = numpy.tanh(voice * drive) / numpy.tanh(drive) * 0.6
	voice += noise(len(voice) / rate, 0.012 + 0.05 * strength)[:len(voice)]
	# short drops of a weak signal
	for _ in range(int(len(voice) / rate * strength * 1.5)):
		at = int(random.integers(0, max(1, len(voice) - rate // 20)))
		voice[at:at + int(rate * random.uniform(0.01, 0.03))] *= 0.35

	gap = noise(0.08, 0.02 + 0.03 * strength)
	opening = [burst(0.05, 0.5), gap, tone(1250, 0.07), gap]
	closing = [gap, tone(950, 0.06), tone(720, 0.08), burst(0.22, 0.35), numpy.zeros(int(0.05 * rate))]
	sound = numpy.concatenate(opening + [voice] + closing)
	os.makedirs(os.path.dirname(os.path.abspath(target)), exist_ok=True)
	if target.endswith(".ogg"):
		soundfile.write(target, numpy.clip(sound, -1.0, 1.0), rate, format="OGG", subtype="VORBIS")
	else:
		soundfile.write(target, numpy.clip(sound, -1.0, 1.0), rate, subtype="PCM_16")


def in_speech_environment():
	python = runtime_python()
	if not python:
		fail("no speech environment in %s: run the setup of pxvoice" % HOME)
	if os.path.abspath(sys.executable) != os.path.abspath(python):
		os.execv(python, [python] + sys.argv)


def serve(args):
	"""for the window: one request per line as JSON, one answer per line"""
	in_speech_environment()
	answers = sys.stdout
	sys.stdout = sys.stderr		# whatever the libraries print does not belong there

	def answer(**data):
		answers.write(json.dumps(data) + "\n")
		answers.flush()

	speaker = None
	for line in sys.stdin:
		try:
			request = json.loads(line)
			if speaker is None:
				answer(status="loading")
				speaker = Speaker(args.device)
			if request.get("radio_file"):
				radio_effect(request["radio_file"], request["out"], request.get("strength", 0.5))
				import soundfile
				answer(status="done", out=request["out"], seconds=round(soundfile.info(request["out"]).duration, 2), device=speaker.device)
				continue
			if request.get("learn"):
				answer(status="learning", device=speaker.device)
				count = speaker.learn(request["learn"], request.get("files"))
				answer(status="done", out=profile_file(request["learn"]), clips=count, device=speaker.device)
				continue
			sample = request.get("sample")
			if not sample:
				request["voice"] = voice_for_language(request["voice"], request.get("lang", "de"))
				if not os.path.exists(profile_file(request["voice"])):
					answer(status="learning", device=speaker.device)
					speaker.learn(request["voice"])
				sample = profile_file(request["voice"])
			os.makedirs(os.path.dirname(request["out"]), exist_ok=True)
			answer(status="speaking", device=speaker.device)
			seconds = speaker.record(request["text"], sample, request["out"], request.get("lang", "de"),
				request.get("radio", False), request.get("exaggeration", 0.5), request.get("cfg", 0.5), request.get("seed", 1),
				strength=request.get("strength", 0.5), pitch=request.get("pitch", 1.0))
			answer(status="done", out=request["out"], seconds=seconds, device=speaker.device)
		except (Exception, SystemExit) as error:
			answer(status="error", message=str(error))
			# after a CUDA error every later request fails, the caller starts anew
			if "CUDA" in str(error):
				break


def speak(args):
	in_speech_environment()

	data = json.load(open(args.file, encoding="utf-8"))
	voices = load_voices(args.file)
	voices.update(v.split("=", 1) for v in args.voice)
	names = [args.id] if args.id else list(data.get("dialogues", {}))
	samples = {}
	for name in names:
		for line in data["dialogues"][name]["lines"]:
			# "voice@0.8": the voice at a lower pitch
			voice, _, pitch = voices.get(line["speaker"], "grunt").partition("@")
			samples.setdefault(line["speaker"], (voice_for_language(voice, args.lang), float(pitch or 1.0)))

	speaker = Speaker(args.device)
	print("speech model on " + speaker.device)
	for who, (voice, pitch) in samples.items():
		if not os.path.exists(profile_file(voice)):
			speaker.learn(voice)
		samples[who] = (profile_file(voice), pitch)

	out = os.path.join(args.out or os.path.splitext(args.file)[0] + "_sound")
	for name in names:
		for i, line in enumerate(data["dialogues"][name]["lines"]):
			relative = "story/%s_%02d.%s" % (re.sub(r"[^a-z0-9_]", "_", name.lower()), i + 1, args.format)
			target = os.path.join(out, relative)
			os.makedirs(os.path.dirname(target), exist_ok=True)
			radio = data.get("speakers", {}).get(line["speaker"], {}).get("radio")
			line["duration"] = speaker.record(line["text"], samples[line["speaker"]][0], target, args.lang, radio,
				args.exaggeration, args.cfg, args.seed + i, args.rate, args.strength, samples[line["speaker"]][1])
			line["sound"] = relative
			print("%s (%.1f s): %s" % (relative, line["duration"], line["text"]))
	save(args.file, data)

	if args.install:
		shutil.copytree(os.path.join(out, "story"), os.path.join(SOUNDS, "story"), dirs_exist_ok=True,
			ignore=shutil.ignore_patterns("clean"))
		print("sounds copied to " + os.path.join(SOUNDS, "story"))
		print("put the dialogue file at mod/fusionxt/maps/<map>_dialogues.json or add it to dialogues.json")


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	commands = parser.add_subparsers(dest="command", required=True)
	v = commands.add_parser("voices", help="build the voice samples from the game sounds")
	v.add_argument("--list", action="store_true", help="only tell which there are, as JSON")
	v.add_argument("--name", help="only this one")
	commands.add_parser("fetch", help="download the speech model")
	r = commands.add_parser("radio", help="make a transmission of a clean recording")
	r.add_argument("source")
	r.add_argument("target")
	r.add_argument("--strength", type=float, default=0.5, help="0 to 1")
	c = commands.add_parser("compare", help="an original recording against a spoken one")
	c.add_argument("original")
	c.add_argument("spoken")
	n = commands.add_parser("learn", help="store voice profiles")
	n.add_argument("name", nargs="?", help="default: all voices with game sounds")
	n.add_argument("files", nargs="*", help="recordings of this voice, default: the game sounds")
	n.add_argument("--device", default="auto", choices=["auto", "cpu", "cuda"])
	m = commands.add_parser("models", help="the models LM Studio offers")
	m.add_argument("--url", default=LLM_URL)
	d = commands.add_parser("serve", help="used by pxvoice")
	d.add_argument("--device", default="auto", choices=["auto", "cpu", "cuda"])
	w = commands.add_parser("write", help="let the LLM write a dialogue")
	w.add_argument("file")
	w.add_argument("scene", help="what happens and what they talk about")
	w.add_argument("--id", help="name of the dialogue, default: the file name")
	w.add_argument("--speakers", default="base=barney,medic=grunt,eng=grunt", help="name=voice, separated by commas")
	w.add_argument("--radio", default="base", help="this speaker is heard over the radio")
	w.add_argument("--lines", type=int, default=6)
	w.add_argument("--lang", default="de")
	w.add_argument("--model", help="of LM Studio, default: a Qwen model if there is one")
	w.add_argument("--url", default=LLM_URL)
	s = commands.add_parser("speak", help="record the lines of a dialogue file")
	s.add_argument("file")
	s.add_argument("--id", help="only this dialogue")
	s.add_argument("--voice", action="append", default=[], help="speaker=voice")
	s.add_argument("--lang", default="de")
	s.add_argument("--device", default="auto", choices=["auto", "cpu", "cuda"])
	s.add_argument("--exaggeration", type=float, default=0.5, help="more: more excited")
	s.add_argument("--cfg", type=float, default=0.5, help="less: slower, calmer")
	s.add_argument("--seed", type=int, default=1, help="another number, another take")
	s.add_argument("--format", default="ogg", choices=["ogg", "wav"])
	s.add_argument("--rate", type=int, default=22050)
	s.add_argument("--strength", type=float, default=0.5, help="of the radio distortion, 0 to 1")
	s.add_argument("--out", help="folder for the sounds")
	s.add_argument("--install", action="store_true", help="copy the sounds into mod/fusionxt")
	args = parser.parse_args()
	if args.command == "voices":
		if args.list:
			own = [os.path.basename(f)[:-6] for f in sorted(glob.glob(os.path.join(HOME, "voices", "*.voice")))]
			known = []
			for name, (label, folder) in VOICES.items():
				known.append((name, label, bool(voice_clips(folder))))
				if voice_clips(folder, True) or name + "_de" in own:
					known.append((name + "_de", label + ", deutsch", bool(voice_clips(folder, True))))
			listed = [name for name, _, _ in known]
			known += [(name, name.capitalize(), False) for name in own if name not in listed]
			print(json.dumps([{"id": name, "name": label, "available": clips or name in own, "learned": name in own,
				"sample": voice_file(name)} for name, label, clips in known]))
			return
		for name, (_, folder) in VOICES.items():
			if args.name == name or (not args.name and voice_clips(folder)):
				build_voice(name)
	elif args.command == "fetch":
		in_speech_environment()
		Speaker("cpu")
		print("the speech model is there")
	elif args.command == "learn":
		in_speech_environment()
		speaker = Speaker(args.device)
		everyone = [n for n, (_, folder) in VOICES.items() if voice_clips(folder)]
		everyone += [n + "_de" for n, (_, folder) in VOICES.items() if voice_clips(folder, True)]
		for name in [args.name] if args.name else everyone:
			print("%s: learned from %d recordings -> %s" % (name, speaker.learn(name, args.files), profile_file(name)))
	elif args.command == "radio":
		in_speech_environment()
		radio_effect(args.source, args.target, args.strength)
		print(args.target)
	elif args.command == "compare":
		in_speech_environment()
		print(json.dumps(Speaker("auto").likeness(args.original, args.spoken)))
	elif args.command == "models":
		print(json.dumps([x["id"] for x in llm(args.url, "/models")["data"] if "embed" not in x["id"]]))
	elif args.command == "serve":
		serve(args)
	elif args.command == "write":
		write(args)
	else:
		speak(args)


if __name__ == "__main__":
	main()
