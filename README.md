# T000R!

A ten-channel rhythm machine in the spirit of the Roland **TR-1000**, as a **VST3** for Windows, the Mac and Linux,
an **AU** for the Mac, an **LV2** for Linux and a **standalone app**. By **swtdr34mz**. Named after the stadium's roar
when the ball hits the net.

Unofficial and independent: not made, endorsed or supported by Roland. Its own circuits in code - modelled after the
classic 808 and 909 rhythm machines - and none of anyone's samples.

![T000R!](docs/panel.png)

## Download

[Releases](https://github.com/swtdr34mz-afk/T000R/releases/latest): `T000R-<version>-Windows.zip` (the VST3),
`T000R-<version>-macOS.pkg` (the installer: VST3, AU, app) or `.zip`, `T000R-<version>-Linux.tar.gz` (VST3, LV2, app).
Or with one click in [P0RT4L](https://swtdr34mz-afk.github.io/#p0rt4l).

**Windows:** the folder `T000R.vst3` into `C:\Program Files\Common Files\VST3\`.
**Mac:** double-click the `.pkg` - it puts everything in place, no Terminal step. The first time, macOS asks once:
System Settings -> Privacy & Security -> Open Anyway.
**Linux:** the `.vst3` into `~/.vst3/`, the `.lv2` into `~/.lv2/`.

Bugs, wishes, sounds: [Discord](https://discord.gg/38wPnGZb7). Support: [ko-fi.com/swtdr34mz](https://ko-fi.com/swtdr34mz)

## The channels

| Channel | Circuits | Knobs |
|---|---|---|
| BD | ACHT + NEUN (MIX) | Tune, Decay, Attack, Tone, Drive |
| SD | ACHT + NEUN (MIX) | Tune, Decay, Snappy, Tone, Snap Decay |
| LT, HT | ACHT + NEUN (MIX) | Tune, Decay, Bend, Noise, Drive |
| RS, HC, CH, OH, CC, RC | ACHT or NEUN (MODEL) | Tune, Decay, Tone (HC: Spread) |

Every channel also has its **level fader**, and - on C1 ... C6 for the selected channel, or all at once in **STUDIO** -
its filter (cutoff, resonance), compressor, pan, reverb and delay sends, **OFFSIDE** (its timing pushed early or late)
and mute. The closed hat chokes the open one.

## The sequencer

Pick a channel with its key, then the 16 step keys switch its steps (**STEP REC**). **PAD PLAY** turns
the step keys into drum pads, **PAD REC** records what you play (or MIDI) into the pattern.

- **A ... H**: eight variations. **CHAIN** + A ... H: a row of them, played in turn.
- **STEP** (ACCENT): the accent lane. **LAST**: a channel's length (polymeters: a 7-step rim over 16).
- **PROB**: a step plays at 100 / 75 / 50 / 25 %. **HAT TRICK**: 2, 3 or 4 hits in one step. **OFFSIDE**: a step early or late.
- **COPY / PASTE** a variation, **CLEAR** a channel, **RANDOM** throws its steps anew, **MUTE** + a channel key.
- **STOPPAGE TIME**: **FILL IN** rolls a fill into the next bar, **EVERY** has one every 2, 4, 8 or 16 bars. The crash
  after a fill is a goal: the scoreboard cheers and counts.

It runs with the DAW's transport; in the app (and with the DAW stopped) **KICK OFF** / **TIME OUT** start and stop it.

## Effects, morph, outputs

ACCENT level; REVERB and DELAY (synced) sends; **MASTER FX** (isolator, crusher, saturator, flanger, phaser, vinyl -
**TYPE** under its ON); **ANALOG FX** (a filter: left low-pass, right high-pass; drive). **STORE MORPH** keeps the sound
as it is; the **MORPH** fader then blends the knobs into it.

Ten separate stereo outputs (BD Out ... RC Out): each carries a copy of its channel, for its own effects in the DAW; the
mix keeps every channel (many hosts count all outputs as on, used or not).
MIDI: the General MIDI drum notes (36 BD, 38 SD, 41 LT, 45 HT, 37 RS, 39 HC, 42 CH, 46 OH, 49 CC, 51 RC); CC 74 moves
the analog filter around its knob. A right click on a knob or fader: the DAW's menu (MIDI learn, automation).

**Step keys for MIDI mapping:** the host sees them as the switches Step 1 ... Step 16 (the selected channel's steps
in the selected variation; in Ableton: Configure, then map them).

**PHONE** (top bar): switch it on and scan the QR code with a phone on the same Wi-Fi - KICK OFF / TIME OUT, the
variations A-H, FILL IN, swing, accent, tempo, MORPH, the ten mutes and faders, the master and the presets, nothing
to install. EDIT on the phone builds your own page (any control of the plugin). Off until you switch it on.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
```
JUCE 8 comes from GitHub. Engine tests without JUCE: `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.

License: MPL-2.0.
