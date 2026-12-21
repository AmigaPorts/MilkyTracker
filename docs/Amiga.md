# MilkyTracker on Amiga

This branch integrates the AmigaPorts master, TiTAN, MED, MUI and MilkyPlayer
work with upstream MilkyTracker. It includes the [Capehill OS4 port](https://github.com/capehill/MilkyTracker/tree/2a3ca89)
and [BeWorld MorphOS port](https://github.com/BeWorld2018/MilkyTracker/tree/58b1878).
The older `milkyplayer-backup` and `sdl-12-backwards-compatibility` heads
were reviewed separately. The tracker uses TiTAN's mixer and shares the
68k main loop and audio across the display builds. The separate MilkyPlayer
prototype is outside the tracker build.

## AmigaOS 3.x

Choose one frontend per CMake build directory. Use the resulting
`src/tracker/milkytracker` binary. The native and MUI builds let you select
a screen at run time.

| AMIGA_FRONTEND | Display and input | Runtime |
| --- | --- | --- |
| NATIVE (default) | 640×480 interlaced planar, 16 colors on OCS/ECS/AGA or 256 on AGA. Window or fullscreen on RTG | OS 3.x, optional Picasso96 or CyberGraphX |
| MUI | Native build with standard MUI selected by default | MUI 3.8, with GadTools setup fallback |
| SDL12 | SDL 1.2 RTG fullscreen, RGB565 software surface | CGX or Picasso96 with CGX support |
| SDL2 | SDL2 RTG fullscreen, RGB565 software surface | Matching sdl2.library v33 in LIBS: for the shared build |

### Optional MUI interfaces

Each Amiga display backend has two independent build options,
`AMIGA_MUI` and `AMIGA_MUI_OCTAMED`. Both default to ON when CMake finds
the SDK. Set either or both to OFF to omit them. Use `AMIGA_FRONTEND=NATIVE`
for a 68k build without MUI. The `MUI` frontend preset needs standard MUI.
MUI loads on request. The regular editor remains available if opening
muimaster.library fails.

| Interface | AmigaOS 3.x | PPC SDL |
| --- | --- | --- |
| Standard | `MilkyTracker MUI RTG Work:Modules/Fairlight` | `MilkyTracker -mui` |
| Classic | `MilkyTracker OCTAMED RTG Work:Modules/Fairlight` | `MilkyTracker -octamed` |

Standard mode keeps the actual PPUI controls, layout and keyboard handling.
On native fullscreen displays a borderless MUI window hosts the editor.
SDL and Workbench windowed displays keep their own editor window and
provide a MUI command window on F12. The 68k `SETUP MUI` combination
selects the MUI display, audio and mixer requester. Plain `SETUP` uses
the original GadTools selector unless the MUI frontend preset is in use.

Classic mode uses a separate 640×256 high-resolution screen on 68k.
The selected editor backend stays open underneath. The title uses
the version from the MilkyTracker build. The pattern monitor shows four
tracks at a time. Click a track number to mute or unmute it. The arrows
above the volume controls page through tracks. CH.MODE changes the
module channel count. The other arrow pairs adjust ticks and instrument.
Click BPM to decrease tempo and its numeric value to increase it.

| Classic control | MilkyTracker action |
| --- | --- |
| PLAY SONG, PLAY BLOCK, CONT., STOP | Start, resume or stop song or pattern playback |
| FILES, MISC, STS | Disk menu, quick options, settings |
| INSTR, NOTES, TRANS, RANGE | Instrument editor, instrument editor, transpose, advanced edit |
| SMPED, SLIST, SYNTH | Sample editor, sample editor, MilkySynth |
| VOL, FILTER | Sample volume and filter tools |
| HEX, DEC | Change the display of volume command parameters |
| MIDI | Settings. MIDI playback is unavailable |
| EDIT, title or pattern area | Return to the PPUI editor for detailed editing |

Use the Amiga screen cycling shortcut to return to the other screen.
These controls use MilkyTracker commands. The classic view does not
implement every original submenu or direct pattern entry. The meters
estimate peaks from a short interval of each active sample.

### Display and audio selection

Run `MilkyTracker SETUP` to choose a display and audio driver. The following
examples skip the selector and load a module. Supply the actual path to your
module. SDL builds use `RTG` for their compiled display.

```text
Stack 250000
MilkyTracker PLANAR Work:Modules/Fairlight
MilkyTracker AGA AHI Work:Modules/Fairlight
MilkyTracker RTG HYBRID Work:Modules/Studio.med
```

* Paula supports the TiTAN direct hardware and mixing modes. Direct DMA
  uses 8-bit chip RAM samples. A 16-bit source keeps its original PCM
  alongside a reduced-precision DMA copy. The sample pool prepares
  half, quarter and eighth rate versions for Paula and Arne as space
  and sample length permit. At note start the driver chooses a version
  that fits the hardware period and loop length. It holds that scale
  until retrigger. Extreme slides can reach the period limit. AHI
  uses the original PCM and needs no extra copies on its own.
* AHI sends the whole stereo mix to unit 0. Install ahi.device, the card
  driver and its audio modes, then configure the unit in AHI preferences.
* Hybrid sends tracks 1–4 directly to Paula and mixes only tracks 5 and up
  for AHI. Select a separate sound card on unit 0 and save the preferences.
  The driver checks ENV:Sys/ahi.prefs and refuses a missing or Paula mode.
  Connect both physical outputs to hear all tracks. AHI latency can shift
  their relative timing. The 68k pump is designed for PAL 50 Hz, using
  two 480-frame stereo buffers at 24 kHz. NTSC timing needs testing.
* For diagnostics, configure with `-DMILKY_AUDIO_TRACE=ON` and redirect
  console output. A completed full AHI write is 1,920 bytes. DMA mask
  `f` indicates all four Paula channels are enabled.

### Build the 68k executables

Use the [amigadev/crosstools images](https://hub.docker.com/r/amigadev/crosstools)
and the SDK's CMake toolchain. The following Bash commands extract the
68k SDK into a new temporary directory. They were tested on x86-64 Linux
with GCC 16.2, CMake and Ninja. Initialize the repository submodules in
a fresh clone first.

```bash
export TOOLCHAIN_PATH=$(mktemp -d)
docker run --rm --entrypoint tar amigadev/crosstools:m68k-amigaos \
  -C /opt/m68k-amigaos -cf - . | tar -C "$TOOLCHAIN_PATH" -xf -
export PATH="$TOOLCHAIN_PATH/bin:$PATH"

build_amiga68k() {
  local dir=$1 frontend=$2
  shift 2
  cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_PATH/lib/m68k-amigaos.cmake" \
    -DTOOLCHAIN_PATH="$TOOLCHAIN_PATH" -DTOOLCHAIN_PREFIX=m68k-amigaos \
    '-DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES=TOOLCHAIN_PATH;TOOLCHAIN_PREFIX' \
    -DM68K_CPU=68040 -DM68K_FPU=hard -DM68K_CRT=newlib \
    -DAMIGA_FRONTEND="$frontend" "$@" && cmake --build "$dir"
}
build_amiga68k build-020 NATIVE -DM68K_CPU=68020 -DM68K_FPU=soft
build_amiga68k build-040 NATIVE
build_amiga68k build-mui MUI
```

The SDL helpers extract specific commits from local Git checkouts of
[AmigaPorts/SDL-1.2](https://github.com/AmigaPorts/SDL-1.2/tree/4335d2325863f5351eaf614ec0bd1db61008e388)
and [AmigaPorts/SDL](https://github.com/AmigaPorts/SDL/tree/f87146cac7dfed8a309aa770694516767ca8920e).
Pass a new output directory to each helper. The first builds a matching
newlib archive and fixes RGB16PC pixel ordering. The second builds the
68030+ shared library and matching inline headers with the SDK's libnix.
It directs SDL diagnostics to T:.

```bash
bash platforms/amiga/build-sdl12.sh ../SDL-1.2 build-lib12
build_amiga68k build-sdl12 SDL12 \
  -DAMIGA_SDL_INCLUDE="$TOOLCHAIN_PATH/usr/include/SDL" \
  -DAMIGA_SDL_LIBRARY="$PWD/build-lib12/libSDL.a"
bash platforms/amiga/build-sdl2.sh ../SDL build-lib2
build_amiga68k build-sdl2 SDL2 \
  -DAMIGA_SDL_INCLUDE="$PWD/build-lib2/include" \
  -DAMIGA_SDL2_INLINES="$PWD/build-lib2/build"
```

For the last build copy `build-lib2/build/sdl2.library` into the guest's
LIBS: directory. The two SDL builds use SDL for video and input only.
They retain the native Paula, AHI and hybrid options.

## PowerPC targets

OS4 and MorphOS build the SDL frontend and use the platform SDL audio
driver for AHI. These SDL2 cross-builds linked successfully. Hardware and
emulator playback on PPC remain untested. The example uses an external
[SDL 2.32.11 MorphOS SDK](https://morphos-storage.net/?id=2468135)
mounted read-only. Point MOS_SDK at its SDK directory. The tested PPC
builds disable zlib because of a C runtime mismatch in the OS4 SDK.
The OS4 example uses headers from the
[official MUI SDK release](https://github.com/amiga-mui/muidev/releases/tag/MUI-5.0-20210831).
The MorphOS compiler image includes MUI headers.

```bash
build_amiga_ppc() {
  local target=$1 dir=$2
  shift 2
  mkdir -p "$dir"
  docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/src:ro" \
    -v "$PWD/$dir:/build" -w /build "${mount_sdk[@]}" --entrypoint sh \
    "amigadev/crosstools:$target" -c '
      target=$1
      shift
      cmake -S /src -B . -DCMAKE_BUILD_TYPE=MinSizeRel \
        -DCMAKE_TOOLCHAIN_FILE="/opt/$target/lib/$target.cmake" \
        -DTOOLCHAIN_PREFIX="$target" -DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES=TOOLCHAIN_PREFIX \
        -DCMAKE_DISABLE_FIND_PACKAGE_ZLIB=ON "$@" && cmake --build . -j8
    ' sh "$target" "$@"
}
MUI_SDK="$HOME/SDK/MUI/C/include"
mount_sdk=(-v "$MUI_SDK:/mui:ro")
build_amiga_ppc ppc-amigaos build-os4 -DPPC_CRT=newlib \
  -DAMIGA_MUI_INCLUDE=/mui -DAMIGA_MUI=ON -DAMIGA_MUI_OCTAMED=ON
MOS_SDK="$HOME/SDL_2.32.11_Libraries/SDK"
mount_sdk=(-v "$MOS_SDK:/sdl:ro")
build_amiga_ppc ppc-morphos build-mos -DAMIGA_SDL_INCLUDE=/sdl/include/SDL2 \
  -DAMIGA_SDL_LIBRARY=/sdl/lib/libSDL2.a
```

* SDL3 is an experimental compatibility path on OS4 and MorphOS. Set
  `-DAMIGA_FRONTEND=SDL3 -DSDL2_COMPAT_ROOT=/path/in/build/environment`
  to a target installation of sdl2-compat backed by SDL3. This needs
  target headers and libraries and has not been built or run.
* WarpOS is experimental. Supply a WarpOS C++11 cross-toolchain file,
  `-DWARPOS=ON` and target SDL2 include and library paths. This selects
  PPC SDL video, SDL audio and the Amiga requester. The SDK needs a
  WarpOS SDL2 build with AHI support. No WarpOS toolchain was available
  to validate compilation, linking or runtime behavior.

## OctaMED and MED SoundStudio

The importer recognizes the MMD0, MMD1, MMD2 and MMD3 signatures. It reads
big-endian fields explicitly, checks file-relative offsets and works with
variable-size blocks, sections, play sequences, command pages, tempo modes,
track volumes and stereo positions. Signed 8- and 16-bit PCM, delta data,
loops, IFFOCT mappings and planar stereo are handled. Stereo samples are
mixed down to mono for the editor.

Use the disk menu's `.med` option to export PCM, synth and hybrid instruments.
The exporter writes MMD1 for
classic songs or MMD3 for wider samples, additional tracks, lower notes
and multiple effects. The editor defaults to XM when opening MED. Export
to a new file and keep the original. The editor converts through XM, so
conversion can lose commands, sequence structure, note ranges and precision.
Export rejects some unsupported features before opening the destination,
including arbitrary XM envelopes, multiple mapped samples, nonzero restart
positions and unencodable effects.

### Synth playback and editing

The player runs separate volume and waveform tables for each voice. It
supports up to 64 waves per instrument, speed, waits, jumps between tables,
slides, vibrato, arpeggios, EN1 and EN2 volume curves and basic hold and
decay. A hybrid instrument starts with a PCM sample. The editor displays
OctaMED command `0Exx` as `Wxx`. Enter a hexadecimal waveform table position
in the effect column. The position is a byte offset into the program.

On AmigaOS 3.x, Paula with `ResampleHW` uses the hardware DMA channels.
When the program switches waves, the driver writes the next loop address
and length and lets Paula finish the current loop. A new note restarts DMA.
This also applies to the first four tracks in Paula + AHI mode.

Keep the module open and export to MED to preserve the waveforms and
programs. A saved XM contains wave zero and an approximate envelope and
vibrato. Reopening the XM loses the program. The sample editor can change
wave zero in place. Replacing the sample buffer detaches the program.
The XM preview envelope does not control the running synth. MED export
rejects incompatible edits to that envelope or vibrato.

The following limitations still apply.

* MilkyPlay accepts up to 64 tracks from MED. The editor limits songs
  to 32 channels. The order and pattern tables each hold 256 entries.
* There is no synth table editor. Hold extensions, unusual table commands,
  timing and pitch can still differ from the original player. The XM
  conversion can drop extra command pages and trailing unused blocks.
* The loader does not implement MMDC packing, linked subsongs, external
  MIDI instruments, SoundStudio echo or all extended effects. MED export
  cannot reconstruct stereo sample pairs.

### Sources and verification

The implementation draws on Teijo Kinnunen's 1992 FileFormat.doc and
Commands supplied with OctaMED Professional 4, the later
[MMD format specification](https://github.com/dv1/ion_player/blob/master/extern/uade-2.13/amigasrc/players/med/MMD_FileFormat.doc),
and the OpenMPT [MED loader](https://github.com/OpenMPT/openmpt/blob/84ca94216d4bca48b8a59fc856c8e63681cb17ea/soundlib/Load_med.cpp)
and [synth player](https://github.com/OpenMPT/openmpt/blob/84ca94216d4bca48b8a59fc856c8e63681cb17ea/soundlib/InstrumentSynth.cpp).
See [OpenMPT-LICENSE.txt](OpenMPT-LICENSE.txt) for attribution and redistribution terms.

On a host with MilkyTracker's normal build dependencies, run the regression
suite from a separate build directory.

```bash
cmake -S . -B build-tests -DMILKYPLAY_TESTS=ON
cmake --build build-tests --target milkyplay_tests
ctest --test-dir build-tests --output-on-failure
```

The test also accepts a source module and an unused output path for a
manual round trip. Supply your own copy of the OctaMED example.

```bash
build-tests/milkyplay_tests /path/to/MODS/Fairlight build-tests/check.med
build-tests/milkyplay_tests /path/to/MODS/Fugue build-tests/edit.med --editor
```

In FS-UAE, load the original and the exported copy separately in OctaMED
Professional v4.00. Start Play Song. Both showed four tracks, four blocks,
the sequence 0, 1, 1, 2, 3 and 125 BPM with four rows per beat. The opening
0907 command sets seven ticks per row. The original and MMD1 export rendered
to identical 44.72-second WAVs with milkycli at 22,050 Hz. This compares
two MilkyPlay renders. It does not establish a sample-accurate match to
OctaMED's hardware playback.

The optional `--editor` step includes the temporary XM conversion used by
the tracker. Fairlight, Fugue and Jarre-Like.MED produced byte-identical
MilkyPlay WAVs before and after each round trip. OctaMED Professional
v4.00 loaded and played the MMD1 exports of Fugue and Jarre-Like.MED.
Its synth panel showed waveforms 0 through 16 for Fugue instrument 4.

For an audio check, play notes 39 and 44 from instrument 4 on one channel
eight rows apart at 148 BPM and six ticks per row. In FS-UAE the second
note had a prominent peak near 779 Hz in OctaMED. Restarting DMA on every
wave change produced extra peaks near 765 and 783 Hz. Using the hardware
loop reload removed those prominent sidebands, with the strongest peak
near 776 Hz. This check covers two notes on an emulated 68040.

The host and AddressSanitizer tests cover generated MMD0–3 files, truncated
samples, invalid offsets, an XM intermediate, independent synth voices,
17-wave programs, jumps, a self-jump, hybrid and PCM export and mixer
routing for two, four and eight tracks. Real-file smoke tests
used Fairlight, Fugue and five files from the
[libxmp test collection](https://github.com/libxmp/libxmp/tree/master/test-dev/data/m)
including OSS.r-type, plus [Amorel’s Stop! and Oldgabba from Modland](https://ftp.modland.com/pub/modules/OctaMED%20MMD2/Amorel/).
All nine produced non-silent audio under AddressSanitizer. Stop! uses 190
BPM with eight lines per beat. That becomes 380 BPM at the editor’s four
lines per beat. The player tracks effective initial tempos up to 624 BPM.
Tempo changes inside patterns are still limited to an 8-bit operand.

OctaMED 4’s Commands guide says FFE stops the song. In Jarre-Like.MED,
block 12, row 50 contains FFE. MilkyPlay stops there at 152.46 seconds.
Removing only FFE in a temporary copy gave 154.55 seconds. The installed
libopenmpt reported 154.88 seconds for the original. The other eight
renders were within 0.8 seconds of libopenmpt’s reported durations.

FS-UAE checks used Kickstart 3.1, PAL and accelerated CPUs with extra fast
RAM. The 68020 soft-float build ran on OCS and ECS. The 68040 build ran
on AGA, Picasso96 uaegfx, SDL 1.2 and SDL2. MUI 3.8
checks covered setup, the full standard editor on RTG and the classic
screen with Fairlight. Stop, Play Block and SMPED were exercised.
The 16-track OSS.r-type test with emulated Toccata showed completed nonzero
AHI writes with no I/O errors and all four Paula DMA channels enabled.
These checks do not measure analog output, long-term synchronization,
stock machine performance or every MUI action. No ROMs, modules, system
libraries or third-party executables are distributed here.
