MAGE suite for macOS (Apple Silicon, macOS 12 or newer)

What's in here
  MAGE, MAGE Spell, MAGE Attuner, MAGE Orb,
  MAGE Omen, MAGE Familiar, MAGE Hex        standalone apps
  VST3/                                     the seven plugins for most DAWs
  AAX/                                      the seven plugins for Pro Tools
  Install MAGE.command                      puts everything in the right place

  MAGE Omen is an instrument: add it to an instrument or MIDI track, not as an insert effect.

  MAGE Familiar is an insert effect: put it on the clean guitar, before the amp. Better still, put
  it on a copy of the clean track with GUITAR turned all the way down.

  MAGE Hex is an insert effect: put it after the amp, or on anything that holds notes.

Install
  1. Right-click "Install MAGE.command" and choose Open, then click Open again.
     (A plain double-click is blocked the first time, because the build isn't signed
     with a paid Apple developer ID.)
  2. It copies the apps to Applications, the VST3s to ~/Library/Audio/Plug-Ins/VST3 and,
     if Pro Tools is installed, the AAX plugins to
     /Library/Application Support/Avid/Audio/Plug-Ins. That last folder is shared by all
     users, so it asks for your Mac password.
  3. Rescan plug-ins in your DAW, or restart it.

  If macOS won't run the script at all, open Terminal and run:
    bash ~/Downloads/MAGE/"Install MAGE.command"
  (change the path if you unzipped it somewhere else).

Pro Tools
  Regular Pro Tools only loads AAX plugins signed through Avid's partner PACE. Until that
  signing is set up, these AAX plugins load only in the Pro Tools Developer build
  (free from Avid's developer site).

Updating
  Download the new zip and run the installer again. It replaces the old copies.
