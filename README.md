![](https://electrotechnique.github.io/etlogo.png)

# Teensy 4.1 based synthesizer using PJRC Audio Board and Audio Lib

Website: [electrotechnique.cc](https://electrotechnique.cc)

Front panel and Main PCB files are now available if you wan to get your own from a PCB facility like JLCPCB.

~~The pcb and front panel to build TSynth are available from [Tindie](https://www.tindie.com/products/electrotechnique/tsynth-teensy-based-diy-programmable-poly-synth/) with SMD 4067 multiplexers, 6N137 opto-isolator, capacitors and resistors fitted.~~ 

The entire cost of parts to build TSynth will be around $99 if you buy components from the cheaper suppliers and the build time around two hours to solder.
Plans for a 3D printed/laser cut enclosure are also available.

Questions: info@electrotechnique.cc

# Flashing firmware
The easiest way: the [web flasher](https://electrotechnique.cc/flash/?synth=tsynth) updates TSynth to the latest firmware from your browser (Chrome, Edge or Opera on a computer), with nothing to install.

Or get the firmware hex file from [RELEASES](https://github.com/Electrotechnique/TSynth-Teensy4.1/releases) and flash it with TyUploader ([TyTools Releases](https://github.com/Koromix/tytools/releases)) or Teensy Loader ([PJRC](https://www.pjrc.com/teensy/loader.html)).

# Patch editor
The [patch editor](https://electrotechnique.cc/editor/?synth=tsynth) shows and changes every setting of a patch from your browser over USB MIDI (Chrome, Edge or Firefox on a computer), and saves patches to TSynth or to a file. It needs firmware V3.04 or later. SysEx.h describes the messages, for anyone writing their own.

# Preset Patches
Format your SD card using [the SD Association formatter](https://www.sdcard.org/downloads/formatter/). Copy all the presets straight on to the card with no other files or folders.

# Instructions

The source code **requires** the latest Teensyduino from [PJRC](https://pjrc.com) to compile. You also need CircularBuffer from Agileware and Adafruit_GFX, which are available in the Arduino Library Manager.
