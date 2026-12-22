## Install

Typically you'd get the (appimage) binary and double-click the `milkytracker` application, or via the commandline:

```bash
$ ./milkytracker
```

> NOTE: in case you've messed up your window resolution (too big to click stuff) try `SCREEN=640x480 NO_SCALE=1 ./milkytracker` to override the config-settings


## Environment flags

| env var       | info                                         |
|---------------|----------------------------------------------|
| NO_SCALE=1    | disabling resizing/scaling UI                |
| FULLSCREEN=1  | force fullscreen (ctrl+enter)                |
| SCREEN=640x480| force window resolution                      |
| SCALE_NEAREST | sharper pixels (default linear filtering is more blurry) for resizing window|
| MIDI_IN=2     | select input port 2 on Linux (default 0, requires RtMidi)|
| HOME          | directory for home-button in filebrowser     |
| NO_OPENGL     | disable hardware acceleration (embedded devices e.g. |
| XDG_CONFIG_HOME | for linux: specifies where to store config |


# Notes on building MilkyTracker

MilkyTracker now uses CMake to produce the build files. This replaces the
previously separately maintained Autotools, Visual Studio and Xcode project
files. Some historic platform-specific build files remain in the platforms
directory - these are untested.

The CMake configuration will auto-detect the platform it is building on, but can
be configured to force an SDL build if required by setting the `FORCESDL`
option.

**NOTE:** The use of `FORCESDL` is for developers only. No support is provided
for SDL builds on Windows/macOS.

# Dependencies

To build the **SDL port** of MilkyTracker (used for Linux) you will need the
following development libraries installed on your system:

- ALSA for Linux MIDI ports, plus RtMidi for the optional direct note input
- JACK (optional)
- SDL2

For all **non-Windows/macOS ports**, the decompression libs (optional):

- lhasa
- zlib
- zziplib

These are also provided as Git submodules, see below.

For example, on Ubuntu 18.04, you might run the following command to satisfy all
of the above dependencies:
```
$ sudo apt-get install libjack-dev liblhasa-dev \
librtmidi-dev libsdl2-dev libzzip-dev
```

Other distros might use different naming schemes for their packages. Please
search your distro's package manager for the above library names.

# Submodules (Windows/macOS only)

The following Git submodules are provided for linking into the Windows and macOS
binaries:

- RtAudio (Windows only)
- lhasa
- zlib (Windows only, macOS provides this)
- zziplib

To obtain these, `cd` to the MilkyTracker source directory and type:

```
$ git submodule update --init
```

# Building

As with most other CMake-based projects, building MilkyTracker requires two
steps:

1. Generating the build files for your desired build system using CMake
2. Invoking the generated build system

## Step 1
At the command line, step 1 is performed as follows:

```
$ mkdir build
$ cd build
$ cmake ..
```

On macOS, add `-GXcode` to the last command to generate an Xcode project instead
of using GNU make.

Note that you could also use the CMake GUI for this step instead of the command
line.

## Step 2
Step 2 varies depending on the target OS/build system.
On Linux and macOS (when using GNU make):

The above steps can be accomplished by running `build.sh`. This will also
attempt to generate a release package appropriate to the current system.

```
$ make
```

On Windows, you will probably have generated a Visual Studio project instead.
Simply open it with Visual Studio and compile the 'MilkyTracker' target.

On macOS, the same applies if you decided to generate an Xcode project using
`-GXcode`. Open the project up and build the 'MilkyTracker' target.

## macOS specific notes

For CLion or Ninja, use the macOS Command Line Tools and initialize the
lhasa and zziplib submodules. CMake builds both libraries in the build
tree. Cocoa creates the application windows and menus at launch, so
these builds do not run Interface Builder or require `ibtool`.

```sh
git submodule update --init src/submodules/lhasa src/submodules/zziplib
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug --target tracker
```

The app is in `cmake-build-debug/src/tracker/MilkyTracker.app`.

The correct way to build a release .DMG for macOS is to run the `build.sh`
script.

## Desktop synchronization

The synth editor has separate **MIDI routing**, **MIDI sync** and
**Ableton Link** pages. Standard builds include the synth editor.

### MIDI ports

Open **MIDI** and choose **Sync via → MIDI clock**. Enable **Virtual MIDI I/O**
and click **Apply**. Connect a sequencer or
a MIDI routing tool to **MilkyTracker** on the Linux ALSA sequencer, or
**MilkyTracker In** and **MilkyTracker Out** on macOS. This creates
software ports. No hardware destination is selected automatically.
The ports belong to the active document and close when you switch tabs.
The existing direct note receiver is independent. Route a keyboard once
to avoid duplicate notes.

- Set an instrument channel in **MIDI routing** to send notes. Use
  **MIDI messages** for message banks and SysEx capture. **Send MED dumps**
  is a separate opt-in because a dump can change hardware settings.
- Enable **MIDI clock in** for MIDI clock, Start, Continue and Stop.
  Set **Out div** to 1 for normal speed, 2 for half speed or 0 to turn
  clock output off. Values up to 24 are accepted.
- MIDI clock input and Link cannot drive the same player simultaneously.
  Switching to Link in the sync dialog turns off MIDI clock input and output.
  Open virtual ports stay available for instrument notes.

Linux builds need ALSA development headers for these ports. Configure
with `-DDESKTOP_MIDI=OFF` to omit the extra ports.

### Ableton Link

Open **MIDI** in either layout and choose **Sync via → Ableton Link**.
Set **Link direction** to **In** to follow a session, **Out** to publish
the foreground song's tempo or **Off** to disconnect. **Link start/stop**
controls transport in that direction. **Link tempo** scales the incoming
or outgoing BPM by 1/2, 1 or 2. Choose **Apply**. The song's stored
tempo stays intact. See [beat grouping and examples](docs/Amiga.md#beat-grouping).
For Live and MilkyTracker on the same Mac, enable Link and Start Stop Sync
in Live. In MilkyTracker, choose **In**, enable **Link start/stop** and
click **Apply**. You can leave virtual MIDI I/O off. The tracker listens
on loopback as well as the default IPv4 interface. **Apply to join Link**
means the change is pending. **Link waiting** means the receiver is active
and has yet to measure a peer.

With **In** and **Link start/stop** on, match **Launch grid** to Live's
global quantization. Use **4 beats** for one bar in 4/4. **From beat** and
**Loop beats** set a [local playback range](docs/Amiga.md#link-launch-and-loop)
for the next remote start. Leave both at zero for the full song.

#### Follow the Live 12 Arrangement loop on the same Mac

Live 12 sends tempo and transport over Link. The optional
[MilkyTracker Remote Script](platforms/ableton/MilkyTracker/__init__.py)
also sends the Arrangement start marker, loop switch and brace positions.
It requires no MIDI routing or Max for Live.

1. Copy the whole `platforms/ableton/MilkyTracker` folder into
   `Remote Scripts` inside your Live User Library. Create `Remote Scripts`
   if needed. The default destination on macOS is
   `~/Music/Ableton/User Library/Remote Scripts/MilkyTracker/__init__.py`.
2. Restart Live and open **Settings → Link, Tempo & MIDI**. Select
   **MilkyTracker** in a free **Control Surface** slot. Leave Input and
   Output set to **None**. Enable **Link** and **Start Stop Sync**.
3. In MilkyTracker choose **MIDI → Sync via → Ableton Link**, **In**,
   **Link start/stop On** and **Apply**. Reopen MIDI. A four-bar loop
   starting at 1.1.1 in 4/4 should show **Live 0+16**. Check **Live loop off**
   when the loop switch is off. Start playback from Live.

The script sends only to UDP `127.0.0.1:20809`. While it is connected,
Live controls the range. Deselect the control surface to return to the
manual range controls. See [Ableton's installation guide](https://help.ableton.com/hc/en-us/articles/209072009-Installing-third-party-remote-scripts)
for custom User Library locations.

Use `-DDESKTOP_LINK=OFF` at configure time to omit Link support.

## Rebuilding internal documentation + default addons file 

The following scripts (rarely) need to be run when one of these file changes:

* `doc/Milkytracker.html` needs `src/tool/generateHelp.sh` (to generate `src/tracker/DialogHelpText.h`)
* `src/tools/addons.txt` needs `src/tool/generateAddons.sh` (to generate `src/tracker/Addons.h`)

> NOTE: don't update `doc/Milkytracker.html`, instead update/mirror https://github.com/milkytracker/manual
