# Amiga integration status

**30 December 2026** · [Feature branch](https://github.com/AmigaPorts/MilkyTracker/tree/feature/amiga-integration) · [PR #57](https://github.com/AmigaPorts/MilkyTracker/pull/57) · [Baseline 7315306](https://github.com/AmigaPorts/MilkyTracker/commit/73153069a3d9881717e63524fa0927078b4fdc11)

**AmigaOS 3.x is ready for wider testing. The branch still needs work before merge.**
The 68k builds run in FS-UAE. Full PPUI and MUI builds open MED files
directly, edit live synth instruments and save linked songs. The separate
68000 GadTools build edits MOD patterns and samples. The main gaps are shared
UI coverage, MED fidelity and hardware validation.

[Screenshots](#screenshots) · [Platforms](#platforms) · [Interfaces](#interfaces) · [Audio](#audio) · [MED and synths](#med-and-synths) · [MIDI and Link](#midi-and-link) · [Verification](#verification) · [Remaining work](#remaining-work)

## Screenshots

Open a thumbnail for the original pixels. **Classic UX** restores the original
MilkyTracker toolbar. To use it, turn on Classic UX and leave OctaMED layout off.

| Platform and backend | Standard | Classic UX | OctaMED |
| --- | --- | --- | --- |
| **Linux PPUI · 640×480** | [![Linux PPUI · 640×480 Standard](screenshots/ppui.png)](screenshots/ppui.png) | [![Linux PPUI · 640×480 Classic UX](screenshots/ppui-classic.png)](screenshots/ppui-classic.png) | [![Linux PPUI · 640×480 OctaMED](screenshots/ppui-octamed.png)](screenshots/ppui-octamed.png) |
| **AmigaOS 3.x PPUI · 640×256** | [![AmigaOS 3.x PPUI · 640×256 Standard](screenshots/ppui-planar.png)](screenshots/ppui-planar.png) | [![AmigaOS 3.x PPUI · 640×256 Classic UX](screenshots/ppui-classic-amiga.png)](screenshots/ppui-classic-amiga.png) | [![AmigaOS 3.x PPUI · 640×256 OctaMED](screenshots/ppui-octamed-amiga.png)](screenshots/ppui-octamed-amiga.png) |
| **AmigaOS 3.x MUI · 640×256** | [![AmigaOS 3.x MUI · 640×256 Standard](screenshots/mui-planar.png)](screenshots/mui-planar.png) | [![AmigaOS 3.x MUI · 640×256 Classic UX](screenshots/mui-classic.png)](screenshots/mui-classic.png) | [![AmigaOS 3.x MUI · 640×256 OctaMED](screenshots/mui-octamed.png)](screenshots/mui-octamed.png) |
| **AmigaOS 3.x GadTools · A500 · 640×256** | [![AmigaOS 3.x GadTools · A500 · 640×256 Standard](screenshots/gadtools.png)](screenshots/gadtools.png) | [![AmigaOS 3.x GadTools · A500 · 640×256 Classic UX](screenshots/gadtools-classic.png)](screenshots/gadtools-classic.png) | [![AmigaOS 3.x GadTools · A500 · 640×256 OctaMED](screenshots/gadtools-octamed.png)](screenshots/gadtools-octamed.png) |
| **AmigaOS 3.x PPUI · 640×480 interlaced** | [![AmigaOS 3.x PPUI · 640×480 interlaced Standard](screenshots/ppui-lace.png)](screenshots/ppui-lace.png) | [![AmigaOS 3.x PPUI · 640×480 interlaced Classic UX](screenshots/ppui-classic-lace.png)](screenshots/ppui-classic-lace.png) | [![AmigaOS 3.x PPUI · 640×480 interlaced OctaMED](screenshots/ppui-octamed-lace.png)](screenshots/ppui-octamed-lace.png) |
| **AmigaOS 3.x MUI · 640×480 interlaced** | [![AmigaOS 3.x MUI · 640×480 interlaced Standard](screenshots/mui.png)](screenshots/mui.png) | [![AmigaOS 3.x MUI · 640×480 interlaced Classic UX](screenshots/mui-classic-lace.png)](screenshots/mui-classic-lace.png) | [Uses the 640×256 screen above](screenshots/mui-octamed.png) |

30 December 2026 · [Linux and original MUI captures](https://github.com/AmigaPorts/MilkyTracker/commit/ff6f4ea98f43150e55b19fc499572bb841958ec8) · [640×256 planar defaults](https://github.com/AmigaPorts/MilkyTracker/commit/c8efa7d426746db8f968af9c7841e8e4a256d3f8) · [Amiga comparisons](https://github.com/AmigaPorts/MilkyTracker/commit/65ef6478a3f544027a36bca1d3e4150a6d2cf17e)

### Compact planar screens

| PPUI · 320×240 | Native MUI · 320×240 |
| --- | --- |
| [![PPUI Main page](screenshots/ppui-small.png)](screenshots/ppui-small.png) | [![MUI Main page](screenshots/mui-small.png)](screenshots/mui-small.png) |
| [![PPUI Scopes page](screenshots/ppui-scopes.png)](screenshots/ppui-scopes.png) | [![MUI Scopes page](screenshots/mui-scopes.png)](screenshots/mui-scopes.png) |

### GadTools on an unexpanded A500

The A500 row above shows the three editor layouts. The following views
show the shared instrument, file, mixer and pattern editing controls.
The captures use a cycle-exact 68000, OCS, 512 KiB of Chip RAM, no slow
or Fast RAM and Kickstart 3.1 in FS-UAE.

| INSTR · sample loop and volume | FILES · save a MOD | OctaMED · eight tracks on four Paula outputs |
| --- | --- | --- |
| [![Instrument volume adjusted to 29](screenshots/gadtools-instrument.png)](screenshots/gadtools-instrument.png) | [![Native file lists and filename entry](screenshots/gadtools-files.png)](screenshots/gadtools-files.png) | [![Eight tracks playing in the shared OctaMED layout](screenshots/gadtools-split.png)](screenshots/gadtools-split.png) |

| BLOCK · every fourth row marked | VOL · track 04 and master set to 54 |
| --- | --- |
| [![Eight tracks with rows 0, 4, 8 and 12 highlighted](screenshots/gadtools-block.png)](screenshots/gadtools-block.png) | [![Track 04 selected in the native volume panel](screenshots/gadtools-vol.png)](screenshots/gadtools-vol.png) |
| **RANGE · echoes pasted to track 2** | **TRANS · replace C-2 with D-2 in one block** |
| [![RANGE with track 2 selected and four-row echoes](screenshots/gadtools-range.png)](screenshots/gadtools-range.png) | [![TRANS with BLOCK selected and D-2 on track 1](screenshots/gadtools-transpose.png)](screenshots/gadtools-transpose.png) |

| Eight pitch slides · 512 KiB A500 | Eight volume slides with vibrato · 512 KiB A500 |
| --- | --- |
| [![Eight MOD channels playing 1xx, 2xx and 3xx through the Paula split mixer](screenshots/gadtools-slides.png)](screenshots/gadtools-slides.png) | [![Eight MOD voices playing vibrato and volume slides on the PLAY page](screenshots/gadtools-volume-slides.png)](screenshots/gadtools-volume-slides.png) |

[Build and use the A500 editor](Amiga.md#a500-gadtools-editor) · [Implementation 6d237736](https://github.com/AmigaPorts/MilkyTracker/commit/6d2377364698a9b8d0563fe46dfe30c272016be0)

### The same sample edit on three Amiga backends

| PPUI · 68040 | Native MUI · 68040 | GadTools · 68000 |
| --- | --- | --- |
| [![PPUI INSTR and SMPED](screenshots/ppui-smped-amiga.png)](screenshots/ppui-smped-amiga.png) | [![MUI INSTR and SMPED](screenshots/mui-smped.png)](screenshots/mui-smped.png) | [![GadTools INSTR and SMPED](screenshots/gadtools-smped.png)](screenshots/gadtools-smped.png) |

All three views show **INSTR** above **SMPED**. After a freehand edit,
Undo and Redo, point 15 appears at row 12 within the 640×64 waveform on
each backend. The A500 saved MOD differed by one byte at that point,
with a signed value of −80. On all three backends, the graph now spans
y=77–140. The status strip starts at y=197 and the meters at y=208.
In PPUI, [**TOOLS**](screenshots/ppui-tools-amiga.png) and **BACK** switch
between the MilkyTracker shortcuts and the selected page without moving
the editor.

### Reproducing the screenshots

The Amiga captures come directly from planar screen memory. The PPUI and
MUI Amiga captures use an emulated 68040 with AHI. The 640×256 image retains the original
pixel grid, so it looks shorter on a square-pixel display. Each view shows
the same [scope test](screenshots/scope-test.py) at a different instant.
To reproduce it, run the script in an empty directory and load `scope.mod`
with the output muted. Add `--channels 8` for the split test.
Refresh the affected PNGs and build reference when
a layout changes. Keep the native dimensions and omit desktop chrome.

## Platforms

| Target | Build and runtime status | Display and audio |
| --- | --- | --- |
| AmigaOS 3.x, 68000 soft-float | Experimental GadTools editor tested on a 512 KiB A500 in FS-UAE | 640×256 OCS, four colours. Direct Paula and split mixing |
| AmigaOS 3.x, 68020 soft-float | Built and run in FS-UAE on OCS and ECS | Direct planar, Paula |
| AmigaOS 3.x, 68040 hard-float | Built and run in FS-UAE on AGA and Picasso96 | Direct planar, RTG, SDL 1.2 and SDL2. Paula, AHI and hybrid tested |
| AmigaOS 4.x PPC | Cross-built and packaged. Runtime untested | SDL2 with AHI through SDL |
| MorphOS PPC | Cross-built and packaged. Runtime untested | SDL2 with AHI through SDL |
| WarpOS PPC | Experimental build configuration only | Needs a C++11 toolchain and a target SDL2 build with AHI |

Both MUI layouts are independent build options. Both were enabled in the
four full Amiga packages. The [SDL3 path on OS4 and MorphOS](Amiga.md#powerpc-targets)
uses SDL2 compatibility libraries and remains unbuilt and untested.

On 68k, native, SDL 1.2 and SDL2 displays are separate builds. The original
GadTools startup selector remains available with `SETUP`. Planar screens
default to 640×256 fullscreen. Select `SMALL` for 320×240, `INTERLACED` for
640×480 or `WINDOWED` for a Workbench window. PPUI defaults
to flat controls. Both MUI layouts support fullscreen and windowed use.
[Display and audio options](Amiga.md#display-and-audio-selection)

## Interfaces

The [68000 profile](../src/tracker/CompactTracker.cpp) uses the same
Standard and Classic UX layout builder as PPUI and MUI. OctaMED uses
the shared PLAY, FILES, INSTR, SMPED, BLOCK, RANGE, TRANS and VOL panels, page selectors and status strip, with
the PAL screen geometry used by MUI. [GadTools](../src/tracker/amiga/GadToolsInterface.cpp)
creates native buttons, lists, scrollers, sliders and text fields. The
pattern and signal areas use Amiga graphics primitives. The editor keeps
a single writable MOD in Chip RAM. **Config** switches layouts without
reloading the song.

**A500 limits.** The 68000 executable is about 118 KiB. It supports four to
eight MOD channels and a subset of replay commands. OctaMED here selects
the interface. MED and XM loading, the remaining OctaMED pages, sample
resizing and recording, synths, MIDI and AHI still require the full build.
Unavailable tools report the limitation in the status area.

The [68000 sample editor](../src/tracker/CompactSample.cpp) works directly
on the MOD sample bytes. The [selection and zoom commands](../src/tracker/MEDSampleEditor.h),
[effects](../src/tracker/MEDSampleEffects.h) and waveform mapping are
shared with the full tracker. The upper and lower pages can be selected
independently. The 68000 build keeps one level of waveform undo.

The [block editor](../src/tracker/BlockTransfer.h) shares track and
block transfers, track shifts and row marking with the full tracker.
The A500 keeps the MOD channel count and 64-row length fixed. Track
and master levels and marks are session settings. In FS-UAE, setting
both levels to 54 produced the expected 45/64 gain on a sustained
full-volume note. Direct Paula and the eight-track split mixer both
returned to full level when reset to 64, with no silent 10 ms interval
during either test.

**RANGE** opens with Ctrl-F10 in all three layouts. The [compact MOD editor](../src/tracker/CompactRange.cpp)
shares its clipboard with BLOCK and its [spread, echo and slide logic](../src/tracker/MEDRangeOps.h)
with the full tracker. In FS-UAE,
NOTE ECHO halved the volume every four rows on track 0. PASTE SELECT
skipped track 1 and copied the result to track 2 starting at row 8.
All 3,388 bytes of the saved eight-channel MOD matched the expected file.

**Pitch slides.** The [68000 player](../src/milkyplay/CompactPaula.h)
plays both RANGE slide types. In a five-channel FS-UAE test, a direct
voice and a split voice rose from about 259 to 318 Hz, returned to
259 Hz and then glided to 346 Hz. The same test ran on all eight voices
at once. A separate direct Paula test confirmed that the transition from
a long attack to its loop kept the new pitch. The [automated tests](../tests/CompactTracker.cpp)
check the mixed samples across buffer boundaries and speed changes.

**Volume slides and vibrato.** The five-channel test paired a direct
voice with a mixed voice playing the same tone. Both rose from level 32
to about 42, held on A00 and returned to 32. Both also glided from about
259 to 338 Hz while changing volume. The [mixer test](../tests/CompactMixer.cpp)
checked each output byte and the loop position on Linux and on an
emulated 68000. Two eight-channel stress runs of about 14 seconds each
had no silent 10 ms windows in FS-UAE. These used a small test MOD and
the shared gain table. If the table cannot fit, rapid volume changes
on several tracks can still interrupt playback.

**TRANS** opens with Ctrl-F9 in all three layouts. The [compact editor](../src/tracker/CompactTranspose.cpp)
uses the full tracker's [pitch and instrument transforms](../src/tracker/MEDTransposeOps.h).
In a five-channel FS-UAE test, changing 16 pitches and 16 instrument IDs
produced the expected 2,492-byte MOD. PLAY TRANSPOSE and TEXT stay in
memory for the current song. Moving playback down two semitones changed
a direct Paula test tone from 129.4 to 115.7 Hz and a split-mixed tone
from 97.2 to 86.8 Hz. Neither change altered the saved patterns.

**A500 verification.** Saving and reopening a note edit in FS-UAE changed
only the three expected MOD bytes. A separate volume edit changed only
the sample volume byte. The five-track and eight-track continuous test
signals ran for 32 and 37 seconds respectively with no silent 10 ms
interval during ordinary playback. Grabbing planar screenshots during a
separate eight-track run caused gaps of up to 50 ms. Split playback moves
the row highlight and prepares the next page between audio writes.

The [timer.device change](https://github.com/AmigaPorts/MilkyTracker/commit/fbe572a9e15968741f08573fe36b7e0172a36c7c)
was tested with four-channel MOD notes spaced five rows apart at
125 BPM and speed 6. The expected interval is 600 ms. Three starts
measured 505, 559 and 552 ms before the change and 603, 601 and 600 ms
after it. The separate eight-track test had signal in all 1,178 successive
10 ms windows. Screen capture stayed off during these measurements.
A five-track test played the same sustained tone on a direct output
and a split output, with an F1F speed command on the first row. The
first onsets were 113 ms apart when the editor refreshed the entire
panel before filling the mixer. Updating just the tempo controls and
preparing all first buffers before starting DMA reduced the separation
to 0.75 ms in FS-UAE. Both signals stayed present through 32 seconds of
level changes, measured in 10 ms windows. Shorter timing variations
remain during gadget input. Real hardware timing and sound quality
remain unverified.

**Repeated triggers.** The [68000 mixer](../src/milkyplay/CompactPaula.h)
now follows the [MOD sequence](../src/milkyplay/CompactMOD.h) while filling
DMA buffers. This lets a note start inside a buffer. The editor and meters
keep their own position on the audible row. Direct Paula voices queue a
replacement attack before releasing the previous loop.

In FS-UAE a short test pulse played on both a mixed and a direct output
every four rows at 125 BPM and speed 6. The first pulse was excluded
from each median. On five tracks the mixed pulses went from 44 ms late
to about 4 ms early. The largest separation in the 46-pulse repeat was
24 ms. On six tracks the median was also about 4 ms early. A separate
eight-track loop restarted all voices every two rows and had signal in
all 1,677 consecutive 10 ms windows. These tests ran on the 512 KiB
profile with screen capture off. They do not establish sample-accurate
alignment between hardware outputs.

The [shared layout](../src/tracker/TrackerLayout.cpp) supplies the main
editor's geometry and control IDs through [TrackerUI](../src/tracker/TrackerUI.h).
[PPUI](../src/tracker/PPUIBackend.cpp) and [standard MUI](../src/tracker/amiga/MUIStandard.inc)
create their own widgets. Selecting MUI bypasses PPUI widgets, SDL video
and RTG display initialization. The [classic PLAY panel](../src/tracker/MEDPlayLayout.cpp)
now defines its geometry, control IDs, slider ranges, order selection and
highlights in tracker code. Native MUI and desktop PPUI share the
[sequence commands](../src/tracker/MEDPageState.cpp) and the status strip.
The standard order, tempo, octave and step controls share one
[command map](../src/tracker/TrackerLayout.cpp) and the alternate panel
positions. [Clone](../src/tracker/OrderEditor.h) preserves blocks outside
the sequence. A test with an unsequenced block and line marks used 13
order edits in 320×240 and 640×480 Linux PPUI and in 320×240 native MUI
on an emulated 68040. All three saved byte-identical MMD3 files.
The controls also passed a live insertion test in PPUI and a live clone
test in MUI with muted host output.

The standard instrument panel shares the [round-robin range](../src/tracker/InstrumentRotation.h),
instrument removal confirmation and compact sample list layout. **%** is
available on the small **Ins.** page and beside the full instrument list.
In a keyboard test, PPUI and native MUI at 320×240 and 640×480 all saved
byte-identical MMD3 files with instruments 01, 02, 03, 01, 02. The test
also covered cancelling and confirming removal of the selected last slot.
The native runs used FS-UAE with a 68040 and AHI. Host audio was muted.

The Fairlight test compared the 640×64 PLAY toolbar in Linux PPUI and
68040 MUI in FS-UAE. With matching octave and spacing, all pixels matched
by colour role in 49 states, including all 32 tick settings. EDIT matched
in 41 comparisons covering octave pairs, advance directions, keypad
modes, program keys, track switches, entry and spacing. BLOCK matched
in 36 comparisons including mixed track counts, row length changes,
clipboard operations, marks and block insertion. RANGE matched
in 16 comparisons covering the track mask, CHORD, RST, selection
endpoints, copying, cancelling and returning from BLOCK. The shared
[RANGE controls](../src/tracker/MEDPageLayout.cpp) now include the
nested RST switch. Linux PPUI tests also exercised keyboard and MIDI
notes in the same chord, with and without an input map, and checked
the echo limits and reversed selections. VOL matched in 30 comparisons
covering both rows of track selectors, the eight volume arrows, typed
limits and returning from PLAY. A Linux PPUI save and reload confirmed
that MED retains separate levels for track 1, unused track 15 and the
master with INFO switched off.

TRANS matched in 62 comparisons covering the scope and instrument
filters, note selection, all 25 playback offsets and annotation edits.
Linux PPUI tests also checked note and instrument replacement, swaps,
deletion with effects preserved, and a MED round trip with a 70-byte
annotation. The signed playback shift survives with INFO on or off.

INSTR matched in 29 comparisons including switching instruments, changing
pitch, finetune and volume, and typing Hold and Decay. The two backends
now build the nested tuning panels from the same layout. A Linux PPUI
test saved and reopened Fairlight with pitch −7, finetune −3, volume 42,
loop start 24, loop length 100, Hold 5 and Decay 7. The first 11 seconds
of each of the 21 test songs rendered identically before and after the
envelope fix at 44.1 and 48 kHz. This checks for a regression in the
editor. The comparison with the original player is tracked separately.

MISC shares the RGB4 sliders, swatches, palette reset and undo, option
states and confirmation choices. Across 28 comparisons with the same
palette, only the disabled backgrounds of Workbench OPEN, CLOSE and DEP2
differed on desktop PPUI. The native slider now clips its thumb to the
gadget bounds so moving it leaves the swatch borders intact.

Standard **Pattern → Misc** uses a [shared dialog](../src/tracker/MEDPageLayout.cpp)
for the eight swatches, RGB sliders, Reset, Undo, Info and path switches.
Classic MUI preserves the absence of a song palette when opening and saving.
In FS-UAE, both MUI layouts and Linux PPUI at 320×240 and 640×480 saved
identical MMD3 files for a two-colour edit and for Undo on an unthemed
song. Standard MUI and PPUI also matched with Info disabled. A PPUI
sample import and export check verified that stripping paths leaves
the instrument name in memory intact.

**Pattern → Misc** also exposes PTKEY, H>B and Save prefs on standard PPUI
and native MUI. PPUI tests at both sizes covered Tab, Shift-Tab, track
copy and paste, and Space with all three shortcut modes. A 320×240 MUI
test in FS-UAE saved the settings, relaunched without the MEDKEYS argument
and verified track movement and H note spelling.

Standard **Misc** now shares the MOUSE2 cursor and mute choice. PPUI
checks at both sizes covered saved preferences, Shift-click selection
and scrolling through 16 tracks with the NO16 display limit. Standard
MUI already fits five or seven tracks. In FS-UAE both resolutions opened
on a two-plane private screen after saving DEP2. Muting and unmuting
through the grid restored the scope and its frame pixel for pixel.
WB Open and WB Close use the native Workbench commands. Tests left
the desktop running.

The shared standard Misc dialog also opens Optimize and uses the OctaMED
confirmation rules for Clear all, Song only and Quit. With a synthetic
MED, Song only produced byte-identical MMD3 files in both layouts on PPUI
and native MUI. Clear all produced matching exports for each layout.
Classic PPUI now starts a four-track MED and resets the instrument selection
even when the previous XM had an instrument above slot 63 selected.

FILES now builds the upper panel from the same layout on PPUI and MUI.
Across 11 states, the toolbar matched outside the filesystem path and
the active field’s 8×8 cursor. PPUI saved and reopened MED, XM, TMM and
MOD through FILES and exported XI, WAV and IFF. Both TMM variants now
reload on 64-bit hosts. A regression test also loads XM immediately after
TMM in the same editor. Tests covered overwrite
cancellation, linked original protection and saving one or all songs.
The two lower lists and the MSG and MAP transfer panels now use the
same layout definitions. MUI uses native listviews and separate scroll
gadgets. PPUI uses list boxes with built-in scrollbars. Volume names and
available disk information depend on the platform. Linux PPUI tests
covered directories, loading and saving both MIDI file types, overwrite
confirmation, Back, Apply and Cancel. A 68040 FS-UAE run exercised all
four native selectors and verified that Back retained the file lists.

[Page navigation](../src/tracker/MEDNavigation.h) now follows the two
independent selections in OctaMED v4. Choosing an upper tool from FILES
restores the lower editor. Choosing a lower editor restores the upper tool.
Repeated page clicks preserve the selection. With OctaMED shortcuts,
Ctrl-F8 opens MIDI sync and Ableton Link in both layouts. The Linux PPUI
and 68040 MUI tests covered switching pages and returning from FILES.
The MUI test also checked keyboard focus after leaving a blank filename.

[SMPED](../src/tracker/MEDSampleEditor.cpp) now uses one sample editor
and [control layout](../src/tracker/MEDPageLayout.cpp) in PPUI and MUI.
MUI uses native buttons and string gadgets. Only the waveform needs a
custom drawing area. The layout follows the v4 control records in hunk 9
at offset 0x134c. Hunk 32 supplies the range, zoom and editing rules.
The echo routine in hunk 18 at 0x1294 feeds each clipped result back
into the next repeat.

**Pattern → Files → SMPED** opens the standard sample tools in PPUI and
native MUI. Numeric range editing, audition, clipboard operations, loops,
effects, conversion and undo use the same commands as the OctaMED page.
**Wave** switches the lower controls between effects and a 288×64
waveform. The standard and OctaMED pages share range selection, zoom,
loop markers, audition and freehand strokes with one undo step per drag.
Only the waveform needs custom drawing. MUI blits the changed columns
during drawing and uses native gadgets for the surrounding controls.
The Size field shares the v4 buffer rules with the OctaMED page.
Retain pads growth with
silence and removes loops on shrink. In PPUI three-button dialogs,
Escape now selects Cancel even if the second button appears first.
Monitor and Record use the same capture controls in both layouts.
**R>SY** shares a per-tab work wave with both synth editors.
The [combined editor](../src/tracker/SynthEditorModel.cpp) can paste,
replace, mix, add, exchange or copy back a selected range.
In a native MUI test at 320×240, the saved MMD3 hybrid retained all
32 original PCM bytes. Wave 1 contained the 28 selected bytes and
100 unchanged trailing zeroes. The mode selector and Apply and Cancel
buttons stay visible while the parameter fields scroll.

Linux PPUI at 320×240 and 640×480 and native MUI at 320×240 produced
byte-identical WAV files after range, loop, reverse, octave, resize and
freehand edits.

Linux PPUI tests covered dragging in reverse, zoom, clipboard edits, loop
positions, preserving a hybrid program through undo and returning from
FILES. In 68040 FS-UAE, volume, echo and CLEAR changed the trace. Undo
restored the original four bitplanes across all 640 × 64 waveform pixels
after each operation. Audio fidelity still needs a listening test.

The [sample rate converter](../src/tracker/MEDSampleTools.h) follows
hunk 32 at 0x1416 and hunk 30 at 0x249c. A local QEMU comparison against
the original 68k routine matched all 1,414,453 output bytes across 135
conversions with zero padding. Tests also cover MilkyTracker’s 16-bit
extension. PPUI and native MUI support period entry, note picking,
both octave buttons and undo in both layouts. All 36 periods from C-1 to
B-3 matched v4 in the standard dialog on Linux PPUI at both sizes and
native MUI at 320×240 in FS-UAE. Picking C-1 as Pitch and C-2 as Dest
halved a 32-point sample. Undo restored the original length.
On the 68040 guest, selecting C-1 as
the destination from C-2 produced the same waveform and length as
lowering by one octave.

PPUI and native MUI share [FREEHAND drawing](../src/tracker/MEDSampleEditor.h).
The preview follows v4 hunk 32 at 0x24c2 for sample positions and levels.
MilkyTracker interpolates between pointer events and commits once on
release. A reversing stroke in 68040 FS-UAE updated the preview during
the drag. Undo restored the signal in all 640 columns and redo restored
the stroke. The Linux tracker test checked the underlying PCM and hybrid
instrument through undo and redo.

**NOISE** and **R>SY** use the [shared SMPED tools](../src/tracker/MEDSampleTools.h).
With controlled raster readings and a fixed source address, 180 noise
tests matched the original 68k routine across 2,354,660 output bytes.
Real AmigaOS 3.x builds read the raster position from graphics.library.
Other targets generate a scanline value and use a relative address, so
individual noise patterns vary. The comparison also covered 18 transfers
to the synth work wave. In 68040 FS-UAE all 128 displayed points matched
the SMPED source before noise, after noise and after undo. Linux PPUI
copied the work wave into a hybrid instrument and retained its PCM range.

**BUFF SIZE**, **MONITOR** and **RECORD** use a [shared recorder](../src/tracker/MEDRecorder.h)
and the v4 controls from hunk 9 at 0x16b8 and 0x16e4. Linux PPUI tests
used a generated signal through SDL’s disk driver. They checked buffer
creation, clear and retain, cancellation, short and full takes, hybrid
instrument data and selection recovery on undo. In 68040 FS-UAE a test
input supplied a known waveform to native MUI. All 640 monitor columns
matched, cancellation preserved the original and redo restored the take.

The standard dialog wraps the monitor at 288 columns. Linux PPUI
passed full and short takes with SDL disk input at both screen sizes.
On a 68040 FS-UAE guest, native MUI recorded a known test input,
cancelled on right-click before recording and discarded a take on Esc.
Stopping with the right button during a longer take saved exactly 1,088
points of test data with the remaining 31,680 points unchanged. Undo and
redo restored the corresponding traces. If the device reports half-duplex
operation, the AHI stereo driver now gives up unit 0 for one input retry.
The emulated Toccata accepted the retry but delivered no samples. After
cancelling a take, auditioning a generated test signal produced five
consecutive nonzero AHI output reports with no driver errors. In the
same guest a missing WAV path produced an error dialog and a subsequent
valid file loaded successfully.

**Hardware checks remain open.** The input timeout preserved the
original waveform. Successful capture on a real Amiga, macOS and PPC
still needs verification. MONITOR is visual only. The v4 parallel-port
sampler and direct Paula input monitoring are not implemented.

**Desktop pattern and meters** follow the 640-pixel classic toolbar.
The OctaMED layout hides the normal scopes and restores their saved
setting on return. At 640×480 with one tab, the pattern area is
640×344 with 41 rows. The [status and history controls](../src/tracker/PPUIMEDFooter.h)
remain visible when SMPED replaces the grid.
PPUI advances the meters before scrolling and repaints exposed areas
while a dialog is open. Linux tests checked both meter banks with
`raveman_v5.med`, with and without the MIDI dialog, and verified that
a single trigger decays to silence. The [pixel tests](../tests/PPUIPlay.cpp)
check the last lit pixel of the gradient, instrument and pitch bars.

**Instrument shortcuts** work in both layouts with OctaMED shortcuts
enabled. Amiga-I opens INSTR in the classic layout or the
[shared instrument fields](../src/tracker/MEDInstrumentFields.h) in
standard PPUI and MUI. Shift-Amiga-I clears the name immediately.
Amiga-R focuses loop start while the fields are open. Linux PPUI and
native MUI on an emulated 68040 passed the Fairlight rename and focus
checks, including standard MUI at 320×240 and 640×480. The PPUI test
also verified that renaming preserves the sample bytes and loop points.

**Pattern → Instr** opens the same dialog with any shortcut scheme.
Both backends share field order, validation and the commands that change
pitch, finetune, Hold, Decay and volume. The loop fields appear for samples
and hybrids. Native MUI at 320×240 in FS-UAE and Linux PPUI at 320×240
and 640×480 saved byte-identical MMD3 files for both the eight-field
sample dialog and the six-field synth dialog. PPUI also passed a hybrid
save and reload check. A separate sample test confirmed that a custom
volume envelope survives a rejected Hold or Decay edit.

**Keyboard and BLOCK clipboard** share one buffer across PPUI layouts.
Linux PPUI and native MUI in 68040 FS-UAE both passed keyboard-to-button
and button-to-keyboard transfers, whole-block cut and paste, and filter
entry. PPUI also passed the held Cut key, copying while playing, all three
slide shortcuts and a MED save and reload with FF8 and FF9.

**Pattern editing** uses the [same cell operations](../src/tracker/MEDPageState.cpp)
in PPUI and native MUI with OctaMED shortcuts. Delete in the note field
clears the instrument too, preventing a stray hold. Shift-Delete clears
every effect column. The Linux PPUI and 68040 FS-UAE checks covered
SPACE=DEL, shifting cells and tracks with Backspace combinations, and
toggling highlights with Tab. Standard PPUI and native MUI show marked
row numbers in reverse video, including marks loaded from MED files.
PPUI saved and reopened a MED with a mark on row 33. Native MUI kept
the mark on the same row while scrolling in 320×240, 640×480 and a
two-plane Workbench window. Toggling the last mark off removes the
optional mask from MED export.

**Pattern fields** in the classic layout with OctaMED shortcuts use
[shared navigation](../src/tracker/MEDKeyEditor.h) and
[shared editing](../src/tracker/MEDPageState.cpp). The six cursor stops
follow the v4 cursor table. Larger instrument sets add a prefix digit.
Linux PPUI tests covered shifted instrument entry, undo, decimal volume,
tempo, saving and reloading, and editing a command without changing a
separate volume. The 68040 MUI test checked cursor positions in native
screen memory, including track boundaries and Alt-arrow navigation.

**FILES in the standard layout** opens from **Pattern → Files** or Ctrl-F1
with OctaMED shortcuts. Both backends use the [shared file controls](../src/tracker/MEDPageLayout.cpp)
and the same format choices as the OctaMED browser. The 320×240 native
MUI guest and Linux PPUI at 320×240 and 640×480 exported byte-identical
MED, XM, TMM, XI, WAV and IFF files from the same test document. A compatible
four-channel MOD also matched after export and a windowed MUI round trip. The standard dialog keeps
each platform’s file picker.

**PLAY in the standard layout** opens from **Pattern → Play** or Ctrl-F2
with OctaMED shortcuts. The [shared controls](../src/tracker/MEDPlayLayout.cpp)
use the same [tempo and sound commands](../src/tracker/MEDPlayCommands.h)
as classic PLAY. Ctrl-F3 opens the instrument fields and Ctrl-F6 opens
Misc. The native 320×240 MUI guest and Linux PPUI at both sizes exported
byte-identical MMD3 files after the same speed, channel, volume and slide
changes. A temporary playback tempo no longer replaces MED starting
tempo and ticks per line on stop. PPUI tests compared exports before
and after playback.

**BLOCK in the standard layout** opens from **Pattern** or **Patn.**
on both PPUI and native MUI. Ctrl-F4 opens BLOCK with OctaMED shortcuts.
The [shared dialog layout](../src/tracker/MEDPageLayout.cpp) exposes
the same 40 commands as the classic panel. Both use the same editor
and clipboard. Linux tests checked command coverage, typed values,
width changes, split and deletion confirmation. The 320×240 MUI guest
verified the expanded 310×180 dialog, row marks, track cut and paste,
expansion and shrinking.

**Chord entry and holds** work in both layouts with PPUI and native MUI.
The [standard pattern panel](../src/tracker/TrackerLayout.cpp) shares all
nine button bindings, including **CHRD** and **Score**, across both backends. On the
320×240 editor this panel is on **Song**. With OctaMED shortcuts, A or Return enters a
single hold. Shift-Return and Shift-A extend the tracks used by the last
chord. Linux PPUI tests covered instrument changes, single-step undo and
redo, MIDI input, saving and reopening a MED, and preserving adjacent
tracks and commands. The 68040 guest handled two simultaneous notes,
their releases, and repeated holds at 320×240 and 640×480.
Checks against the v4 font tables covered the hold and dash strokes in
the 4-, 12- and 16-track grids.

**OctaMED shortcuts** in both layouts use the [shared key map](../src/tracker/MEDShortcuts.h)
for the ten programmed number keys and keypad sequence commands. Shift
and Caps Lock both recall a programmed cell. Caps Lock leaves keypad 0
and decimal on the ordinary keypad map. Only Ctrl turns them into insert
and delete commands. See the [keypad table](Amiga.md#optional-octamed-shortcuts).

**EDIT keypad** selection now uses the [same commands](../src/tracker/MEDPageState.cpp)
in PPUI and native MUI. The v4 executable resolves two ambiguities in the
shortcut sheet. Shift+Left decrements and Shift+Right increments. Keypad
multiply searches the current track from the cursor upwards. MAP2 accepts
a single instrument character after keypad Enter, including A–V. Linux
PPUI tests checked that this leaves pattern bytes and the cursor row intact
with recording enabled. FS-UAE checks covered both banks with a 63-slot
MED and unavailable targets with an eight-slot MED. The Cocoa build
cross-compiled for arm64. Physical Mac keypad input still needs testing.

**SLIST** is available in both layouts with PPUI and native MUI.
The [standard dialog](Amiga.md#sample-library) opens beside MIDI on
the instrument panel. Both layouts fill the lists and handle selection
and scrolling through [TrackerUILists](../src/tracker/TrackerUI.h).
Linux PPUI tests covered a filtered directory scan, WAV import, XI export,
canceling and retrying deletion, and switching layouts with unsaved index
changes. On 320×240 the native MUI window measured 302×147. After scrolling
five entries, selecting the first visible MIDI patch and adding it to a
second directory, the saved index contained `Patch06::M7/6`.
The native ASL drawer chooser also passed a scan of a test directory.
The saved index included the XI and WAV files and excluded a subdirectory
and a Workbench icon.

**[Score](Amiga.md#editing-the-score)** opens the staff editor in standard
PPUI and native MUI. It uses the [shared layout](../src/tracker/MEDPageLayout.cpp)
and [notation commands](../src/tracker/MEDPageState.cpp). The compact view
shows four rows at a time and retains accidentals and ties from earlier
rows in the bar. Tests check every column in 3/4 and 4/4. Linux PPUI and
the 68040 guest at 320×240 and 640×480 advanced from row 1 to 5 to 7
after a four-row note and a two-row rest. The guest retained row 7 on
reopening. Linux PPUI also retained the time signature across a layout change.

The v4 keypad step table
in hunk 17 specifies five names for fast scrolling. Linux PPUI and
68040 MUI in FS-UAE both scrolled a 42-name list by one and five,
stopped at the last 13 names and kept the list in place after NAME DEL.

Both backends imported a MIDI entry without a sample file and saved it
back as `Lead::M16/128`. Linux PPUI also saved and reopened a MED with
that route and a 70,274-frame sample in the same slot. A malformed entry
left the route unchanged. FILE DELETE ignored a file named Lead when
the selected entry was a MIDI patch.

Both backends use the [same octave rules](../src/tracker/MEDShortcuts.h) for samples
and MIDI instruments. The tests compared native bitplanes with the
PPUI framebuffer. They cover the toolbar
below the title, excluding the desktop shortcut rows. The [desktop preview](Amiga.md#octamed-controls-in-desktop-ppui)
is available under **Config → Layout → Global → OctaMED layout**. At 640 pixels
wide, click the right arrow next to Layout to show Global. A [PPUI test](../tests/PPUIPlay.cpp)
checks the toolbar, all 16 channel switches and commands on all eight
[additional upper panels](../src/tracker/MEDPageLayout.cpp). Linux desktop
testing covered staff entry, live synth table entry, bank edits and reset
cancellation, SLIST sample loading and XI round trips,
index edits, disk deletion and cancellation, all seven EDIT advance controls,
INFO, both PATHS switches, H>B, page transitions, number entry,
palette restoration, loading
from FILES, MIDI routing and restart. Native Mac testing is pending.

**Pattern → Synth** opens the [live MED command tables](Amiga.md#med-command-tables)
in standard PPUI and native MUI. Both use the same [cursor and keyboard
commands](../src/tracker/MEDSynthView.cpp) as the classic layouts.
Linux PPUI at 320×240 and 640×480 and native MUI at 320×240 on a 68040
in FS-UAE saved byte-identical MMD3 files after editing a hybrid instrument.
The test changed both tables and speeds, inserted a waveform transition,
checked the protected final byte and preserved the PCM sample.

**Pattern → Synth → Wave** exposes drawing, line entry, undo, shape
generation, range edits, mixing and the per-tab work buffer in both
standard layouts. **Bank** adds selection, resizing, insertion, deletion,
interpolation and reset. The [shared controller](../src/tracker/MEDLiveSynth.cpp)
protects hybrid PCM wave zero. Bank operations stop playback before
replacing buffers. Point edits redraw the signal without rebuilding the
dialog. Native MUI uses text buttons, string gadgets and a signal area.

Linux PPUI at both sizes and native MUI on a 68040 in FS-UAE saved the
same 3,708-byte MMD3 after appending a hybrid wave, copying from Work,
drawing points and a line, undoing, clearing a range and reversing it.
The original 32-byte PCM sample stayed intact.

The classic table cursor outlines one field at a time. The
[PPUI test](../tests/PPUIPlay.cpp) checks the six 10×10 outlines against
the coordinates from the original program. In native MUI, moving between
all six positions on a four-plane screen changed only the outline pixels.
The values underneath stayed visible.

The [shared staff](../src/tracker/MEDStaff.h) now shows tied notes,
rests and dotted durations. In 394 single-track comparisons, symbol
values, pitch positions and tie endpoints matched the original 68k
notation routine run under QEMU. The cases covered 3/4, 4/4, Hold,
transposition, cuts and short final bars. In a separate four-bar MED
test, Linux PPUI and native MUI in 68040 FS-UAE agreed on ink positions
in the 516×76 note area after accounting for the cursor. All 48 track
switches, five presets and ten note and rest selectors matched by colour
role on the first bar. Some captions still differ.

The multitrack comparison covered 642 bars with 2, 4, 8 and 16 tracks.
All 30,763 symbol records matched the original 68k routine, including
note order, overlapping flags and accidentals. On a four-track MED file,
Linux PPUI and native MUI agreed on the ink positions in the note and
key signature areas across 18 states, including overlapping ghost parts.
The comparison accounts for the two cursor styles. It checks placement
against v4 and compares the rendered pixels between the two backends.

The [print controls](Amiga.md#printing-from-the-staff) use the same
commands in PPUI and MUI. On a four-track MED, Linux and 68040 FS-UAE
produced identical HTML scores and pattern listings. Chrome printed
the HTML header and four bars to a two-page PDF. Direct Amiga text
printing through `PRT:` has not been tested with a physical printer.

The 320×240 editor shares the hexadecimal keypad, expanded typing
keyboard and Jam geometry. **Exp.** opens the same [four rows of
keys](../src/tracker/SIPButtons.h) in PPUI and native MUI. Both
backends entered the same mix of lower case, capitals and punctuation
in a song title. In FS-UAE the 68020 build recorded a held Z across
a pattern break, an S tap with a key-off effect and a held Q under
CAMD clock. The resulting XM preserved the title and note positions.

PPUI uses its existing piano widget. MUI uses native keys and a scrollbar
to reach [all 96 pitches](../src/tracker/TrackerPiano.h). In FS-UAE the
saved XM cells confirmed C-0, C#0, B-7 and notes entered after switching
keyboards and resizing Jam. With a CAMD clock, a held on-screen C-4
started in the first pattern and ended on row 0 of the next. A tap on
row 1 kept its key-off effect. In planar PPUI, two cycles through the
expanded typing keyboard restored the original input panel each time.

The standard layouts share [RANGE](../src/tracker/MEDPageLayout.cpp)
through **Pattern → Range** or Ctrl-F10 with OctaMED shortcuts. The
compact and full Linux PPUI tests covered selection, cut, copy, paste,
masked paste, spread and clear. In 320×240 native MUI on 68040 FS-UAE,
a Shift-click rectangle stayed on the same three tracks and rows after
scrolling. Reopening RANGE retained the mask and chord settings. Saving
an XM after Spread 3 placed the three test notes on consecutive tracks
and rows.

Ctrl-F7 with OctaMED shortcuts opens **VOL** in both layouts.
Standard PPUI and native MUI use the same [volume editor](../src/tracker/MEDVolumeEditor.h).
Both Linux PPUI sizes and 320×240 MUI in FS-UAE saved the same 16 track
levels and master level in MMD1. The checks included an unused track
and numeric entry outside the 1–64 range.

Ctrl-F9 with OctaMED shortcuts opens **TRANS** in both layouts.
In standard mode **Pattern → Trans** opens the same [dialog layout](../src/tracker/MEDPageLayout.cpp)
in PPUI and native MUI. It uses the classic [edit commands](../src/tracker/MEDPageState.cpp)
for pitch changes, note and instrument replacement, scope, playback transpose
and song text. Instrument steppers let you choose both numbers without
leaving the dialog. The regular Transpose tool remains available.
Linux PPUI at 320×240 and 640×480 and native MUI at 320×240 in FS-UAE
saved byte-identical MMD3 files after a block edit and again after a
whole-song edit. The test covered note and instrument replacement, pitch
shift, playback transpose, annotation and cancelling a confirmation.

Ctrl-F5 opens **EDIT** in either layout with OctaMED shortcuts. Standard
**Pattern → Edit** uses one [dialog layout](../src/tracker/MEDPageLayout.cpp)
in PPUI and native MUI. Both layouts share [control updates](../src/tracker/MEDEditView.h),
[cursor movement](../src/tracker/MEDAdvance.h) and programmed effects.
Linux PPUI at 320×240 and 640×480 and native MUI at 320×240 in FS-UAE
saved byte-identical MMD3 files after keypad selection, three-row spacing,
track changes and numbered-key entry. The files also matched after entering
effect C20 one digit at a time and recalling it with Left Alt on another row.

**The shared interface is incomplete.** Many dialogs still construct PPUI
controls directly. Some tools are available only in the classic layout.
Those controls and actions still need to move behind the shared interface
for full GadTools coverage.

| Area | Working today | Remaining gaps |
| --- | --- | --- |
| Standard MUI | Small and full layouts, native buttons, lists and strings, clickable numbered scopes, live MIDI song and block recording, pattern entry, undo and ASL file requests | One document at a time, incomplete tabs and editing tools |
| Config, Help, Instr and Sample | Separate native actions. Synth opens explicitly from the editors | Configuration, sample and instrument editors cover a subset of desktop controls |
| Classic MUI | 640×256 layout, MilkyTracker title and version, low-colour in-app welcome page, native controls, in-app FILES browser and saved MED palettes | Typography, remaining control details and complete parity across screens |
| Classic transport and display | PLAY and transport highlights, order controls, BPM/SPD sliders, channel mutes, track borders, activity bars and waveforms | The vertical meters approximate the original copper gradient using eight dithered pens |
| Classic PPUI | Nine shared top panels, [staff notation](../src/tracker/MEDStaff.h), [SLIST](../src/tracker/MEDLibrary.h), in-app file browsing, shared PPUI theme and MED palettes, programmable keys, [live SYNTH](../src/tracker/MEDLiveSynth.cpp), [classic grid](../src/tracker/ClassicGrid.h), NO16, MOUSE2, E1–E3, PTKEY, SAVE PREFS and the in-app welcome page | Exact desktop spacing and native-only Workbench and depth controls. PPUI retains its tabs and volume-digit navigation |
| Classic editing | INSTR, BLOCK, EDIT, MISC, VOL, TRANS, RANGE, SLIST, SYNTH, SMPED, staff entry, printable scores and text listings. Standard layouts also have FILES, PLAY, INSTR, BLOCK, EDIT, MISC, RANGE, VOL, TRANS, SLIST, live synth tables and waves, sample tools and the score editor | Direct graphical printing to printer.device is missing |
| Keyboard | Optional [MEDKEYS](Amiga.md#optional-octamed-shortcuts) in both MUI layouts, plus programmable input maps | PPUI offers OctaMED v4 in Config → Misc. → Edit mode. Full shortcut coverage remains open |

Custom drawing remains for the pattern, scopes, meters, notation and waveform
areas. Native graphics operations scroll the pattern text while the cursor
and dividers stay fixed. Windowed tests with the 16-track *Butterfly Flew
Away* found no blank pattern fields over 320 sampled frames after the redraw fix.
Stock-machine latency still needs measurement.

## Audio

- **Paula** uses hardware DMA. The [sample pool](../src/milkyplay/SamplePool.cpp)
  prepares rate and bit-depth variants without the old per-channel scale pointers.
  Extreme pitch slides can still reach the hardware period limit.
- **AHI** mixes the full song to unit 0. If AHI or a separate hybrid card
  cannot open at startup, the 68k build falls back to Paula.
- **Paula mixing** pairs tracks on physical outputs in the classic five-
  through eight-voice modes. Wider songs can share outputs in banks of four
  at additional CPU cost.
- **Hybrid** sends tracks 1–4 directly to Paula and mixes the rest on a
  separate AHI card. The Apollo Arne path uses up to 16 hardware voices
  first. The default 40 ms DMA delay and 50% hardware level were calibrated
  with emulated Toccata. Physical card balance, long-term sync, NTSC and
  Apollo hardware remain unverified.

## MED and synths

**Choose MED explicitly when saving and keep the original file.** The
standard desktop editor still defaults to XM. OctaMED layout uses the format
highlighted in FILES. [MED import and export](Amiga.md#octamed-and-med-soundstudio)
now work directly in PPUI and both MUI layouts without a temporary XM file.

| Area | Implemented | Limits |
| --- | --- | --- |
| Files | Import MMD0–MMD3 and compressed MMDC. Export classic and SoundStudio MED. Choose a linked song and save Current or All | No MMDC compression on save. All requires compatible linked records and a shared instrument bank |
| Patterns | Variable widths, high notes, line marks, unused blocks and up to four command columns including gaps | 32 editor tracks, 64 player tracks, 256 orders and patterns each. No page selector. Further command columns are ignored |
| Song data | Timing, playback transpose, track levels, panning, annotations, MIDI data and colours | The active song's sequence is flattened and its block titles are lost. Pasting into a narrower block copies only columns that fit |
| Playback | PCM, synth and hybrid instruments, live wave switching, hold and decay, BPM/SPD and many MED effects | Some table commands and hardware timing still need verification. SoundStudio echo and some extended effects are missing. Stereo samples are mixed to mono |
| Synth editor | [Shared tools](Amiga.md#synth-playback-and-editing) for MilkySynth sample generation and live MED table, wave and bank editing | XM renders a live synth to a PCM sample. Its program and MIDI routing cannot be recovered from the XM |

MED export supports up to 63 instruments. New XM documents can export
with 128 reserved slots when every slot above 63 still has its empty
editor defaults. Export rejects references above 63, multiple mapped
samples in one instrument and effects it cannot encode. After identical
VOL edits to a new eight-track document, Linux PPUI and native MUI on
68040 FS-UAE exported byte-identical MMD3 files with INFO enabled.
XM export rejects MED blocks over 256 rows when included in the output.

### Classic MED playback checks

The shared player uses integer PAL periods and the original high octave
mapping for MMD0 and MMD1. Four-voice software playback schedules the next
tick from the CIA timer latch, including speeds above 250 ticks per second.
MIDI columns outside the selected audio mode no longer double the samples.
Pure synth notes restart the program while keeping the oscillator running.
The synth volume table sets the channel level directly.

A private set of 21 MMD1 songs was rendered at 44.1 and 48 kHz on Linux.
Each song was also recorded from OctaMED Professional 4.00 in PAL FS-UAE.
The desktop editor and player controller were checked on the openings.
For the 48 kHz renders, median stereo waveform correlation per song ranged
from 0.945 to 0.999 across active 100 ms windows after local time alignment
and emulator crossfeed compensation. The comparison allows differences in
overall gain. Some sections still diverge, including a late timing shift of
about 2.13 seconds in one song. These results do not establish exact parity.
Native macOS audio, real Paula
DMA timing, external MIDI sound and exact analog filtering remain unverified.

## MIDI and Link

These features are optional on **AmigaOS 3.x** and accessible from PPUI
and both MUI layouts. Linux and macOS now build the same
[Link session controller](../src/tracker/TrackerLink.cpp) for PPUI.
[Desktop MIDI ports](../INSTALL.md#midi-ports) use ALSA on Linux and
CoreMIDI on macOS. CAMD and desktop ports share the note and transport
handler, output queue handling and MED message dispatch. PPC support
remains outstanding.

- [Reset MIDI effects](Amiga.md#reset-midi-effects) works with OctaMED
  shortcuts in both layouts. The emulated 68040 CAMD loopback captured
  all 32 messages per reset in classic MUI with Paula and standard MUI
  with AHI. Linux PPUI passed the same checks in both layouts. Queue
  tests cover clock division, held notes, preset changes and a Stop
  that cancels a future MIDI clock.
- [CAMD](Amiga.md#camd-midi-on-amigaos-3x) handles notes and clock in both
  directions, transport, output division from 1 to 24, controllers, pitch
  bend, presets, SysEx capture, message banks and keyboard/MIDI maps.
  **INSTR → MIDI → When routed** selects MIDI only or Hybrid for keyboard
  previews and song playback. A Linux PPUI keyboard test captured the
  outgoing Note On and Off messages and detected a local sample start
  only in Hybrid. MED round trips covered both routing masks, PCM,
  live synths and synths with PCM wave zero. The optional MilkyTracker
  tags are not guaranteed to affect playback in other MED readers.
  Both MUI layouts support polyphonic MIDI preview through the channel
  picker shared with PPUI. In FS-UAE a CAMD sender drove four Paula voices,
  six split voices and five simultaneous notes on both AHI and Paula + AHI.
  Replayer traces confirmed that releasing a displaced key left its
  replacement playing.
- [Multitrack MIDI recording](Amiga.md#record-midi-into-a-song-or-block)
  shares track selection, note placement and release handling across
  PPUI and native MUI. FS-UAE tests used CAMD and AHI with the OctaMED,
  640×480 standard and 320×240 compact layouts. Two notes with velocity
  and independent releases landed on tracks 0 and 2. On both full layouts,
  releasing a displaced key left the replacement intact. A Linux PPUI
  test exercised both layouts, including note delay and bounds checks.
- **Shift-click Play Song** starts recording at the first order. Standard
  and OctaMED MUI produced identical XM files from the same clocked CAMD
  input with AHI on an emulated 68040. The note started on row 0 of one
  pattern and ended on row 0 of the next. A short tap on row 1 kept the
  note and its key-off effect. Linux PPUI reproduced the same cells in
  both layouts. It also kept the first note intact when a key held from
  the previous take was released after restarting.
- MIDI Continue preserves the next tick and the fraction of a tick until
  it is due. Song Position Pointer can seek into a row. In FS-UAE a CAMD
  sender stopped five clocks into a twelve-clock row. The next note
  arrived on the eighth clock after Continue. A separate half-row seek
  put it on the seventh. OctaMED layout with Paula and standard MUI with
  AHI returned identical clock, transport and note messages.
- [Ableton Link](Amiga.md#ableton-link-on-amigaos-3x) can join or create
  IPv4 sessions, follow beat phase, change tempo and send or receive transport.
  The shared MIDI page switches between MIDI clock and Ableton Link.
  Link offers Off, In and Out with half, normal or double tempo. Desktop
  discovery includes loopback. A same-computer Linux test with an Ableton
  SDK peer confirmed peer counts on both sides, tempo changes from 117
  to 143 to 128 BPM, start and stop with Link In selected. [Beat grouping](Amiga.md#beat-grouping) maps musical beats to
  the tracker clock for XM, MOD and MED. The Linux tracker followed an
  SDK peer from 125 to 150 to 100 BPM with an SPD 200 song. Its 16-row
  pulse remained visible as 282.88 BPM. [Link In launch and loop](Amiga.md#link-launch-and-loop)
  support a selectable grid and a local beat range. Four Linux tests
  reported playback 1.4–4.5 ms after the SDK peer's bar boundary with
  desktop mixer preparation and packet arrival timestamps. The previous
  range was 17–27 ms. These measured transport state only. Changing the
  poll interval from 6 to 33 ms shifted measured phase by 13.5 ms before
  the timestamp fix. With the fix, the largest phase error in the same
  Linux loopback test was 0.17 ms. In a separate 48 kHz mixer test, a
  510 ms pause in polling left the MED song 780–790 ms behind the clock.
  With desktop audio following the last valid measurement, all 256 note
  starts stayed within one sample of the simulated clock across three
  tempo changes and buffer sizes of 128, 512 and 2048 frames.
  Live 12 does not send loop points over Link.
  The optional [Live 12 Remote Script](../INSTALL.md#follow-the-live-12-arrangement-loop-on-the-same-mac)
  supplies the Arrangement start marker and loop over localhost. A simulated
  Live set and the Linux tracker verified 16 beats, 12 beats and loop off
  during playback. MIDI Clock input also accepts Song Position Pointer
  followed by Continue. Real Ableton Live and hardware MIDI still need an
  end-to-end timing check.
  Link and MIDI clock input are mutually exclusive. MIDI clock output can
  follow Link, including at half rate. The Linux receiver followed a local
  SDK peer at 125 BPM for 144 pulses and produced 72 MIDI clock events
  between Start and Stop. This test ended at the software MIDI queue.
- Linux passed a live ALSA sequencer test on 7335268a. A local peer
  sent note-on, note-off and 72 clock pulses to the tracker. It received
  36 pulses at half rate with Start, Stop, Continue and Stop in order.
  In a second pass the peer received 64 pulses spaced 10 ms apart, with
  a maximum delay of 456 microseconds. Stop cancelled two pending pulses.
  A separate software-port test covered split SysEx capture. The macOS
  application and CoreMIDI ports still need testing on a Mac.
- Tests used a guest CAMD peer and the official Link SDK with a local
  multicast forwarder for FS-UAE. Physical MIDI and DAWs on a real LAN
  still need testing.

### Clock timing on 68k

A CAMD receiver in FS-UAE timed 384 pulses per run with the OctaMED
layout, an emulated 68040 with FPU and JIT off. Butterfly Flew Away
uses 140 tracker BPM and five ticks per row. With four rows per beat,
20 tracker ticks produce 24 MIDI clocks. The interval is 14.88 ms,
or 29.76 ms at half rate. The earlier 17.86 ms target assumed 24 tracker
ticks per beat. Both full-rate comparisons use 68040 release builds.

| Internal clock on Butterfly | Mean interval | 95th percentile | Longest | Intervals below 2 ms |
| --- | ---: | ---: | ---: | ---: |
| Paula, before (6fe6028d) | 14.86 ms | 20.48 ms | 21.50 ms | 98 |
| Paula, scheduled (7335268a) | 14.88 ms | 15.94 ms | 18.88 ms | 0 |
| Paula, half rate (MinSizeRel) | 29.76 ms | 30.08 ms | 33.73 ms | 0 |
| AHI stereo, before (6fe6028d) | 15.12 ms | 53.63 ms | 137.02 ms | 82 |
| AHI stereo, scheduled (7335268a) | 14.88 ms | 14.98 ms | 15.14 ms | 0 |

The output task now spaces internally generated clocks across audio
buffers and between tracker ticks. Results vary between runs. In a
separate MinSizeRel run on AHI one interval dropped below 2 ms and the
longest reached 29.57 ms.

The same receiver measured 384 MIDI clocks per run with Butterfly
following a local Link timeline. These runs used MinSizeRel builds.
At 125 BPM, one clock is due every 20 ms. At 250 BPM, two clocks
fall in each 20 ms Paula update.

| Link to CAMD | Mean interval | 95th percentile | Longest | Intervals below 2 ms |
| --- | ---: | ---: | ---: | ---: |
| Paula, 125 BPM before (7335268a) | 20.02 ms | 20.54 ms | 40.38 ms | 3 |
| Paula, 125 BPM scheduled | 20.00 ms | 20.10 ms | 20.23 ms | 0 |
| AHI, 125 BPM before (7335268a) | 19.98 ms | 56.19 ms | 61.95 ms | 79 |
| AHI, 125 BPM scheduled | 20.00 ms | 20.09 ms | 20.23 ms | 0 |
| Paula, 250 BPM scheduled | 10.00 ms | 10.11 ms | 10.24 ms | 0 |

On Linux, an ALSA loopback test received Start 171 µs after the Link
deadline and all 64 clocks within 435 µs of their deadlines. Canceling
a launch sent no transport messages. Stop canceled four queued clocks.
In standard MUI, 72 incoming MIDI pulses produced 36 at half rate with
Start, Stop, Continue and Stop in order. These local measurements
exclude DAW launch latency, physical MIDI interfaces and network latency.

## Verification

The branch includes the committed histories of both sibling checkouts,
AmigaPorts master, TiTAN, the MED and MUI experiments, upstream master,
and the Capehill OS4 and BeWorld MorphOS ports. Other WIP heads were
reviewed selectively. Local experimental edits were left in their original
checkouts, including the prototype that created MUI objects inside PPUI.

| Check | Result at the tested revision |
| --- | --- |
| Host and sanitizer suites | Four tests passed in each configuration, including [PPUI PLAY](../tests/PPUIPlay.cpp). [MED and mixer](../tests/MEDAndMixer.cpp), [layout](../tests/TrackerLayout.cpp) and [Link clock](../tests/LinkClock.cpp) |
| Local builds | Eight 68k configurations compiled. Clean 68020, 68040, OS4, MorphOS and Linux packages passed archive checks |
| MED round trips | Fairlight, Fugue, Hybrid, TTUNE and a generated four-column song produced byte-identical MilkyPlay WAVs at 22,050 Hz before and after an editor load and save |
| FS-UAE | All three interfaces preserved four command columns and an unused 37-row block with a line mark. A two-song collection saved unchanged byte-for-byte |
| Classic layout | [PLAY checks](../tests/ClassicPanel.py) passed for 14,929 frame and margin pixels and two sliders on native bitplanes. Other panels have separate checks |
| macOS | The Apple Silicon app compiled and linked on Linux against macOS SDK 26.1. A reported launch that exits with status zero still needs native verification. |
| Remote CI | [Jenkins #105](https://jenkins.amigadev.com/job/MilkyTracker/job/PR-57/105/display/redirect) passed on `7c147bd1`. Builds #103 and #104 assigned the Linux package to ARM64 workers. The x86-64 image now runs on amd64 Docker workers. |

The [compatibility investigation](Amiga.md#sources-and-verification) used the
format documentation, OpenMPT, disassembled OctaMED Professional 4 shareware
routines and files exchanged with the original program. Matching MilkyPlay
renders establish round-trip consistency. Original hardware playback can differ.

The [Jenkins pipeline](../Jenkinsfile) uses `amigadev/crosstools` and
[parallel targets](../JenkinsEnv.json). Slack calls were removed. The shared
[CPM initialization](../cmake/CPM-init.cmake) matches AROSBootstrap and
sata.device. Project dependencies stay in [CMakeLists.txt](../CMakeLists.txt).
OS3, OS4 and MorphOS use CMakeAmigaCommon. CAMD bindings use SFD.

## Remaining work

1. Verify native macOS startup and CoreMIDI input and output.
2. Finish MIDI input and output, MIDI sync in both directions and Ableton Link across platforms. Keep CAMD specific to Amiga and expose the same controls on Linux and macOS. Check residual AHI and Link clock jitter and longer takes with external hardware. Check clock division with physical gear and Link with a DAW on a LAN.
3. Put layout and actions in tracker code. Route every control through the shared UI interface to the selected backend. Close the gaps between layouts.
4. Complete the PPUI OctaMED layout on Linux and macOS. Finish spacing and verify the full keyboard and mouse workflow against MUI.
5. Preserve more SoundStudio data and complete command-page editing, effects and synth playback.
6. Finish classic control and font details against the original routines and native screen data.
7. Measure 68k latency and hybrid balance on physical hardware.
8. Extend the 68000 profile beyond MOD, verify more replay effects and check mixer quality and memory limits on a real A500.
9. Run OS4 and MorphOS on target systems, validate SDL3 and obtain a WarpOS toolchain.
