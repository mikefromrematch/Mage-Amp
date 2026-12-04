# MAGE

A modern high-gain guitar amp simulator inspired by boutique metal amplifiers, with a rune-inspired blue/pink UI.
Built with JUCE 8 as a **VST3 plugin**, an **AAX plugin** for Pro Tools (see `packaging/PRO_TOOLS_SIGNING.md`) and a **standalone app** (for playing at home without a DAW).

## Signal chain
```
Input (ch 1) → Noise Gate (pre or post) → Octave → [4x oversampled: Drive → 3-stage Preamp → Bass/Mid/Treble
→ Power amp (Master, Presence, Depth)] → Cabinet (IR or built-in 4x12) → Low/High Cut → Delay → Reverb → Output
```
- Guitar input is mono (input channel 1); the output is stereo (delay and reverb are stereo).
- With **Tempo Sync** on, the delay follows the host tempo and the TIME knob becomes a NOTE knob (1/16 … 1/2).
- **LOAD IR** accepts WAV/AIFF cabinet impulse responses; **BUILT-IN** switches back to the internal cab voicing.

## UI tips
- Hover a knob to see its value; double-click to reset; scroll wheel works too.
- The window can be resized from the corner — everything scales evenly.
- Undo/redo buttons in the header cover every knob and switch change.

## Presets
Six factory presets are built in. User presets are saved as `.magepreset` files in `~/Documents/MAGE/Presets`.

## MAGE Omen
A cinematic FX instrument: risers, drops, impacts, atmospheres, arps, braams and machines, all synthesised, plus
Swallow, which makes them out of your own audio. Put it on an instrument track.
- Eight pads play from MIDI notes C1 to G1 (36-43, with C3 as middle C). Their lengths are in beats and bars, so a
  2-bar riser started two bars early peaks exactly on the downbeat.
- **Build & Hit** (note G#1, 44) plays one pad and lands up to three others on its peak. **STUTTER** chops the end of the build
  into faster and faster repeats. **SILENCE** cuts everything, reverb included, just before the hits, and the build peaks at
  the cut. **TAPE DEATH** there is OFF, INTO HIT (the build slows to a stop just as the hits land) or ON HIT (the hits land,
  then everything slows to a stop). All three only apply to Build & Hit.
- **PROPHECY** rolls a whole transition at CONJURE's strength and plays it: a build, an impact, a sub drop and a tail. Closed
  padlocks keep parts as they are. It's one undo step.
- **TAPE DEATH** (note A1, 45) slows everything Omen is playing to a stop. The box under it sets how long that takes, in Build & Hit too.
- **Doom pad**: drag it to change everything Omen plays, while it plays. Right is CHAOS (wilder, less steady), up is DOOM
  (heavier, darker, bigger), and bottom left leaves your sounds alone; double-click goes back there. The knobs don't move and
  the timing doesn't change. Automate it as **Chaos** and **Doom**, or right-click it for MIDI Learn. Exports use its position.
  It's saved with the session, not in kits.
- **Swallow**: drop an audio file on a pad. RISE, HIT, HOLD and DIE (slows to a stop like a tape) set what it becomes. Omen uses the first 12 seconds after any silence. It keeps its own pitch (use TUNE);
  only the sub follows KEY. The audio is stored inside the session; saved sounds and kits keep it in
  `~/Documents/MAGE/Omen Samples`, so copy that folder along with them.
- **Arps** build to the peak like risers: pick a synth, pattern, chord and speed. SPEED UP doubles the notes on the grid.
- **Braams** are huge distorted brass blasts. PULSE repeats the blast every two beats, every beat or every half beat.
- **Machines** are motors, gears, sirens and scraping metal. RISE, HIT, HOLD and DIE set what they do, as for Swallow. The
  gears' teeth land on the grid, and a rising siren arrives on the key note.
- **WARP** is a second page of knobs for every pad: RING (ring modulator), RESON (a tuned metal tube; RESON TUNE is in
  semitones from the key), SHIFT (frequency shift, off in the middle), CRUSH (fewer bits, lower sample rate) and WOBBLE,
  which moves the pitch, filter or volume in time with the song. A pink light on its tab means some of it is on.
- Drops and everything that hits (braams too) have **SUB** and **SUB LENGTH**: a clean mono sub on the key note that skips the drive, filter and
  reverb. When two pads' subs overlap, one plays at a time so they can't cancel out.
- **CONJURE** makes a new version of the selected pad's sound, names it and plays it. SUBTLE, BOLD or WILD sets how far it
  strays. Type, length and tune stay, and so does anything with its padlock closed. LEVEL is matched to the built-in
  sounds unless it's locked. Each conjure is one undo step. Locks are saved with the session, not in kits.
- The disk button next to a pad's sound saves it to **Your sounds** in the sound list (`~/Documents/MAGE/Omen Sounds`).
  Deleting a saved sound doesn't change the pads, kits or sessions that use it.
- Everything pitched follows KEY. Kits (`~/Documents/MAGE/Omen Kits`) don't change KEY or TEMPO.
- Drag a WAV straight to a DAW track; renders are kept in `~/Documents/MAGE/Omen Renders`.
- In the standalone app, keys 1-8 play the pads, Space is Build & Hit, T is Tape Death and Esc stops.

Code: `src/omen/OmenDSP.h` (the engine, no JUCE), `OmenSounds.h` (built-in sounds and kits), `OmenConjure.h` (new versions
of sounds), `OmenProphecy.h` (whole transitions), `OmenClips.h` (the user's audio), `OmenRender.h` (offline rendering, shared by the waveform view and WAV export).

## MAGE Familiar
A synth that follows your guitar, one note or power chord at a time.

- **Where to put it:** it has to hear the **clean guitar (DI)**, not the amp. The best setup is a copy of the DI track with Familiar on it and **GUITAR** turned all the way down, so the synth has its own fader and doesn't go through the amp. You can also put it on any track and send the DI to its **sidechain**. Once there's sound in the sidechain, it follows that instead of its own track.
- **LOWEST STRING:** set this to your tuning (E2 down to B0, so basses work too).
- **LIVE** is for playing. A burst of noise comes in with the pick and the note joins once it's sure, typically 20 to 50 ms later. Low notes and chords take longest.
- **MIX** is for recorded parts. It looks 64 ms ahead, so the right note starts with the pick. The DAW makes up for the delay; don't play through it.
- **Layers:** **SUB** (a clean low end), **GROWL** (a wide, snarling saw wall), **STRINGS** (fades in behind you) and **HAUNT** (struck metal on every pick). Each has its own pitch, from two octaves down to two octaves up.
- **LEASH** is how closely it follows bends and vibrato, **HUNGER** how much picking harder opens it up, **GLIDE** the slide between notes, **LINGER** how long it hangs on, **DRIVE** distorts everything but the sub, and **WAKE** is how loud you have to be to wake it.
- Presets leave LOWEST STRING, LIVE/MIX, GUITAR and WAKE alone.
- It hears single notes and power chords, not full chords. A palm-muted note right after an open power chord that contains it can come out as the chord's root.

## MAGE Hex
Six rhythmic effects ("curses"), each with its own step pattern. The patterns can have different lengths and speeds, so they
drift against each other until LOCK pulls them back together.

- **Where to put it:** after the amp, or on anything that holds notes: power chords, synths, drones, drums.
- **CHOP** cuts the volume, **MAW** is a growling filter, **RUST** folds the sound over on itself, **METAL** is a ring modulator, **SHATTER** crushes it and **ECHO** throws single steps into a delay.
- Click a ring, or a curse at the bottom, to edit it. Drag across the bars to draw its pattern. **STEPS** is its length (1 to 16) and **SPEED** how long each step is. **AMOUNT** is how strongly the steps are felt and **SLIDE** how smoothly one runs into the next.
- **LOCK BACK TOGETHER** starts every pattern again every 1, 2, 4 or 8 bars, or never. The text next to it says how long they'd take to line up by themselves.
- **CURSE IT** makes new patterns for every curse that's on. The knobs stay where they are, and undo brings the old patterns back.
- It follows the song's tempo, time signature and position, so a part sounds the same every time you play it. With the song stopped (and in the app, which has its own TEMPO) the patterns start from the top with the first note after a silence.
- Every knob, switch, length and speed can be automated. The steps themselves can't.
- Presets leave MIX, OUTPUT and TEMPO alone. User presets are in `~/Documents/MAGE/Hex Presets`.
- How it differs from Spell: Spell moves the audio around in time (reverses, repeats, stutters). Hex never does, apart from ECHO. It only changes how each moment sounds.

Code: `src/hex/HexDSP.h` (the engine, no JUCE), `HexPresets.h` (the factory presets).

## Build locally
Install CMake and Xcode Command Line Tools, then:
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
The last build step (`sign_bundles`) re-signs any app or plugin whose signature no longer
verifies, for example after changing only an icon. If you build single targets with `--target`,
add `sign_bundles` to the list.

## Automated macOS build
GitHub Actions builds the standalone app on pushes to `main` and on manual workflow runs (Actions → *Build MAGE macOS App* → *Run workflow*, any branch). The zipped app is published as a workflow artifact.

This project is an early prototype. The amp voicing needs listening tests with a real guitar.
