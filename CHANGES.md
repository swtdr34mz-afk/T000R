# T000R! – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.3
- Closing the plugin window while a menu is open no longer risks a crash <!-- no-announce -->

## 2.2
- **STEMS**: one click and every drum is a WAV of its own, plus the whole mix, all the same length from the first beat on. They land in Documents/swtdr34mz/T000R/Stems <!-- no-announce -->

## 2.1
- Fixed: a small click when a channel is hit again while it still sounds, most on soft hits and rolls. The old hit now fades out from exactly where it was. <!-- no-announce -->
- The choke of the open hat and the fade between two hits take the same time at every sample rate (at 96 kHz they were twice as fast). At 48 kHz nothing changes. <!-- no-announce -->

## 2.0
- In D4WN: variations BEAT can't show (tracks of odd lengths) are safe now. BEAT could take one for an empty pattern and write over it. It also knows that there are eight of them, so a clip's steps always show on the panel <!-- no-announce -->

## 1.9
- Fix: a step your DAW switched in the moment the project was saved is saved too. <!-- no-announce -->
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.8
- UNDO and REDO in the top bar, for steps and presets (Ctrl/Cmd + Z, with Shift to go forward). <!-- no-announce -->
- In D4WN, BEAT shows the variations A to H and plays the chain as the song: the machine adds chance, HAT TRICK, OFFSIDE, swing, accents and its fills. <!-- no-announce -->

## 1.7
- Fix: C1-C6 always turn the channel you selected - after picking one in SEQ they still turned the old one. <!-- no-announce -->
- Fix: TAP and TEMPO work while your DAW is stopped (KICK OFF then runs at that tempo); while it plays, the DAW's tempo counts. <!-- no-announce -->
- Fix: in SEQ, a right click on tempo, swing or a knob opens the DAW's menu (MIDI learn) instead of moving it. <!-- no-announce -->
- The scoreboard shows long names and values in full, on two lines. <!-- no-announce -->
- The TRACK arrows go through the channels left to right as the mixer shows them, and no longer unmute them. <!-- no-announce -->
- STEP REC leaves PROB, HAT TRICK, OFFSIDE and LAST; a step switched off on the panel keeps its chance, hits and timing too. <!-- no-announce -->
- COPY on the panel and PASTE in SEQ (or the other way round) work together. <!-- no-announce -->
- Tooltips and manual put right: MORPH, STORE MORPH, MIX, ENGINE, FM TYPE, SAMPLE, Separate Outs. <!-- no-announce -->
- The window opens a little smaller the first time, so it fits into small screens and FL Studio's frame. <!-- no-announce -->

## 1.6
- Fix: with a DAW's clock every step now plays exactly once - at some buffer sizes and tempos steps came twice or not at all, also when the DAW loops. <!-- no-announce -->
- Fix: FILL and its goal also come while the DAW loops a single bar. <!-- no-announce -->

## 1.5
- SEQ: the step you set shows in the STEP panel at the bottom right (drag a field up/down); right click still holds it. <!-- no-announce -->
- A step switched off keeps its chance, hat trick and offside; switch it on again and they are back (CLEAR still wipes).
- SEQ: the tempo next to SWING (drag it, double click for 126); bigger type.

## 1.4
- SEQ: click a step and swipe sideways to paint the row - on, or off when the first step was set. A whole row is cleared in one move. <!-- no-announce -->

## 1.3
- The save window closes after SAVE: it no longer stays on screen

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.7.8
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.7.7
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.7.6
A channel muted in the SEQ view (or anywhere) comes back with a click on its blinking key on the panel
New: a SAMPLE button in the SEQ view loads a sound file for the selected channel
ANALOG FX: switched on with the filter in the middle and DRIVE at 0 it leaves the sound untouched (it used to add level and saturation); DRIVE now starts at 0

## 0.7.5
- The STUDIO button on top is now SEQ (the step sequencer view), the panel's STUDIO mode is now SOUND; the plugin opens again in the view it was left in
- SWTD Link: in the D4WN DAW the step rack names its lanes after the ten instruments, locks their own knobs per lane and switches the machine to DAW mode <!-- no-announce -->

## 0.7.4
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->

## 0.7.3
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.7.2
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.7.1
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.7.0
- New STUDIO view (the STUDIO key in the top bar), the same as in HERZRASEN: all ten channels as rows of the variation's steps with probability, HAT TRICK and OFFSIDE on the trigs, a meter and mute per channel, LAST dragged at a row's end, the accent lane, a strip of each channel's main knobs
- The variations A-H as tiles on top (shift-click: in or out of the chain), the swing, the held step's fields (right-click a step), COPY / PASTE / CLEAR and the ten pads below

## 0.6.4
- The variation keys A-H can now be MIDI-mapped in your DAW (Ableton: Configure, then press a variation key) - each is its own parameter "Variation A" ... "Variation H", so a pad can switch patterns

## 0.6.3
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.6.2
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.6.1
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.6.0
- New: every channel has a SOUND ENGINE – ANALOG (the 808/909 circuits as before), FM or SAMPLE (in SELECTED CHANNEL)
- New: FM with seven types – KICK, SNARE, TOM, METAL, BELL, WOOD, GROWL; TUNE and DECAY as always, CTRL 1 sets the FM depth
- New: load your own samples (WAV, AIFF, FLAC, MP3, OGG) on any channel – TUNE sets the pitch, DECAY below the middle shortens it; saved with the project and in your presets
- Panel: the single channels now read CLOSED HH, OPEN HH, HAND CLAP, RIDE, CRASH, RIM SHOT from left to right (the mixer follows); knobs and keys spread evenly and centred in every group; bigger step keys, lit in cyan like the scoreboard; a longer MORPH fader with a proper slot and scale

## 0.5.10
- Fix: knobs and caps are fully solid - nothing shows through them anymore.

## 0.5.9
New: DAW mode (in the preset menu) - the sequencer stays quiet and your DAW plays the drums by MIDI notes; DAWLESS as before is the default. Saved with the project. (Thanks Mywpmusic for the idea!)

## 0.5.8
- New: Cmd/Ctrl-click a knob and type its value (Enter sets it, Esc or a click elsewhere cancels).

## 0.5.7
- Fix: no more click when you turn a knob fast or automation jumps it - every knob now glides over a few milliseconds, and the channel filter, MFX and analog FX fade in and out instead of switching hard.

## 0.5.6
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.5.5
New: SEPARATE OUTS (in the preset menu, and as a host parameter): a channel routed to its own output leaves the stereo mix and plays only there, after its fader; reverb and delay stay on the main out (thanks to Zelman on Discord)

## 0.5.4
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.5.3
Bitwig: the built-in sequencer now also runs when the T000R! track is not selected or armed (thanks to deep_space on Discord)

## 0.5.2
The hand clap fader has its cap back (thanks to Zelman on Discord)

## 0.5.1
New: the 16 step keys can be MIDI mapped. They show up in the DAW as the switches "Step 1" ... "Step 16" (Ableton: Configure, then MIDI map them like any knob): each one sets or clears its step of the selected channel in the selected variation, and follows the panel when you change channel or variation (thanks to AA on Discord)

## 0.5.0
New panel layout, the same sound and the same controls: the scoreboard sits in the middle of the head (with volume, swing, tempo, TAP and STOPPAGE TIME beside it), the effects stand in a column on the left, the four layer channels have their own blocks of six knobs, the six single channels a row below, and all ten faders sit together in the MIXER with each channel's key under its fader. The selected channel is on the right; the step keys' modes, the pattern keys and the variations run in a row above the 16 steps. Your projects, presets and patterns load as before.

## 0.4.0
<!-- no-announce -->
- New names on the panel, same sounds: the two circuit models are ACHT and NEUN, the step modes STEP REC, PAD PLAY and PAD REC.

## 0.3.1
Fixed: in some hosts only the reverb and delay came out (Logic and the other Audio Unit hosts), or only the clap (Bitwig on the Mac): those hosts count all of T000R!'s extra outputs as on, routed or not, and the channels had left the mix for them. Now every channel always stays in the mix; its own output (BD Out ... RC Out) carries a copy. Thanks to Moonscientistco and silicon1138 for the reports
The extra outputs are written safely even when a host hands over outputs that share memory

## 0.3.0
New: PHONE REMOTE. Click PHONE in the top bar, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets KICK OFF / TIME OUT, the variations A-H, FILL IN, swing, accent, tempo, MORPH, a mute and a fader for every channel, the analog and master FX, reverb, delay, volume and the presets - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of T000R!, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.2.0
The sound, much closer to the real machines. Every circuit was measured against recordings of a real TR-808 and a real TR-909 (the pitch and how it sweeps, the decay, the spectrum octave by octave) and rebuilt until it matches; on average the spectra now lie about 3 dB from the originals (before: almost 9).
- 808 kick: rung like the bridged-T it is (58 Hz falling to 50), its real decay range, TONE opening the click as on the original
- 909 kick: the sweep from about 200 Hz down to 50 in 8 to 25 ms, the quick first drop, the short decay of the real one (it was far too long); ATTACK a softer, more natural click
- Snares: the 808's two resonators at their real pitches (172 and 339 Hz) and its snares where the original has them; the 909's two triangle cores and its brighter noise
- Toms: the 808's nearly steady sines, the 909's triangle sweep with its lower partial and noise; both with their real lengths
- Rim shot, clap (the claps never quite evenly spaced, the room tail as on the originals), hats, cymbals and ride with the originals' spectra and lengths; the 909's crash and ride end where its memory ends
- Analog: every circuit has its own small tolerances, no two hits are quite alike, the pitch drifts slowly as a warm circuit does, the metal's six oscillators run free (each a little off, never quite square), a transistor VCA on every channel and an analog summing bus with a gentle top-end roll-off
Your patterns and knobs stay as they are; the kits sound closer to the originals (the 909 kick in particular is shorter and punchier).

## 0.1.0
First release: a ten-channel rhythm machine in the spirit of the Roland TR-1000.
BD, SD, LT, HT as LAYER channels: an 808-style and a 909-style circuit under one MIX knob.
RS, HC, CH, OH, CC, RC with their own 808 / 909 MODEL switch.
Every channel: tune, decay and its own CTRL knobs, a level fader, filter, compressor, pan, reverb and delay sends, OFFSIDE timing, mute.
The TR step sequencer: 16 steps, variations A-H with CHAIN, an accent lane, LAST per channel, probability, HAT TRICK (2, 3 or 4 hits a step), OFFSIDE per step, swing.
STOPPAGE TIME: a fill every 2, 4, 8 or 16 bars (or once with FILL IN) - the crash after it is a goal, and the scoreboard cheers.
Master FX (isolator, crusher, saturator, flanger, phaser, vinyl), analog FX (filter and drive), MORPH between two sounds.
STUDIO view: every channel's every parameter at once.
Ten separate outputs (switch them on in your DAW), General MIDI drum notes in, CC 74 on the analog filter.
15 factory kits with their patterns, your own presets, tooltips and the ? manual.
