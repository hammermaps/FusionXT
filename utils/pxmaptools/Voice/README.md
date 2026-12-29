# pxvoice

Sprache aus Stimmproben für Dialoge (`game_dialogue`). Nutzerdoku:
`documentation/docs/eng/tools/voice_dialogue.md`.

| Datei | Inhalt |
| --- | --- |
| `Runtime.cs` | eigenes Python (python-build-standalone, Prüfsumme) + Pakete + Modell |
| `Backend.cs` | ruft `voice_dialogue.py` (eingebettet, Quelle `scripts/`), Dienst mit geladenem Modell |
| `MainWindow.cs` | Reiter Sprechen, Gespräch (LM Studio), Einrichtung |

Aufrufe: `pxvoice`, `pxvoice --check`, `pxvoice --setup`, `--root <Projekt>`.

Fallen: `chatterbox-tts` verlangt `torch 2.6`, das die RTX-50-Karten nicht kennt: Installation mit `--no-deps` und `torch 2.8 cu128`.
`~/.local/share/fusionxt-voice` (`FUSIONXT_VOICE_HOME`) enthält Laufzeit, Modell, Stimmprofile; nichts davon committen.
