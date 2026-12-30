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
| NATIVE (default) | 640×256 planar by default, 320×240 or 640×480 interlaced, 16 colors on OCS/ECS/AGA or 256 on AGA. Window or fullscreen on RTG | OS 3.x, optional Picasso96 or CyberGraphX |
| GADTOOLS | 68000 Standard, Classic UX and OctaMED layouts, 640×256 PAL, four colours, Paula | AmigaOS 3.x, no accelerator or MUI required |
| MUI | Native build with standard MUI selected by default | MUI 3.8 |
| SDL12 | SDL 1.2 RTG window or fullscreen, RGB565 software surface | CGX or Picasso96 with CGX support |
| SDL2 | SDL2 RTG window or fullscreen, RGB565 software surface | Matching sdl2.library v33 in LIBS: for the shared build |

### A500 GadTools editor

The experimental 68000 executable runs on a PAL A500 with 512 KiB of
Chip RAM and AmigaOS 3.x. It uses native GadTools controls on a two-plane
Intuition screen. Use the **68000-gadtools** package or the `build-000`
command below. The default layout is Standard. These Shell examples
show the three choices. Omit the filename for an empty four-channel pattern.

```text
Stack 16384
MilkyTracker Work:Modules/test.mod
MilkyTracker CLASSIC Work:Modules/test.mod
MilkyTracker OCTAMED Work:Modules/test.mod
```

- **Config** switches between Standard, Classic UX and OctaMED for this
  session. Switching stops playback and keeps your edits.
- **File**, **Load** or **FILES** opens the shared FILES page. Select a
  module and click **LOAD SONG**. To save, choose **SAVE SONG**, enter a
  new filename and press Return. An existing file is never overwritten.
  The list shows up to 128 entries with names up to 30 characters. You can
  also type a directory and filename. Loading requires room for both modules.
- **Play song** restarts at order zero. **Play block** loops the current
  pattern. Return continues from the cursor. Space stops playback.
  Click a scope or an OctaMED track switch to mute. The OctaMED PLAY
  sliders set MOD tempo (32–255 BPM) and speed (1–31 ticks per row).
  Release the slider to apply the new value. Fxx commands in the
  pattern can change either value during playback.
- To enter notes, stop and press Help or click **R**, **Rec** or **E**.
  Select a cell with the mouse or arrow keys. Use the Z and Q rows to
  enter notes, F1 and F2 for octaves and Del to clear a cell.
- **Pattern**, **Patn.**, **BLOCK** or Ctrl-F4 opens the block editor.
  Choose a track by clicking the pattern or using Left and Right.
  **CUT**, **COPY**, **PASTE** and **SWAP** use one buffer for tracks
  and whole blocks. They start at row zero. Swapping a block with a
  single track leaves the other buffered tracks intact. **FREE BUF**
  releases the buffer. **INS.TR** and **DEL.TR** shift tracks within
  the existing width. Inserting a track discards the rightmost track.
  Stop playback before editing. The MOD stays at 64 rows per pattern.
- The numbered **BLOCK** buttons toggle marks every 1, 2, 3, 4, 8 or
  16 rows from row zero. **0** clears the pattern marks. Tab toggles
  the current row on the main editor and BLOCK pages.
- **RANGE** or Ctrl-F10 opens the range editor from any layout. Click
  the first cell and Shift-click the opposite corner, or use **SELECT
  TRACK** or **SELECT BLOCK**. **COPY** and **CUT** share the BLOCK
  buffer. **PASTE** starts at the cursor. **PASTE SELECT** skips tracks
  disabled in the top row without consuming a column from the buffer.
  **SPREAD** distributes successive rows of the leftmost selected track
  over two, three or four tracks, replacing the destination cells.
- Enable editing with Help for **NOTE ECHO** and **SLIDE**. Echo halves
  the volume every **DIST** rows until it reaches an occupied cell, falls
  below **MIN** or runs out of selected rows. **SLIDE VOL** fills in Cxx
  values between two volume commands. **SLIDE 1** moves the destination
  note to the start of the glide and writes 3xx. **SLIDE 2** keeps both
  notes and writes 1xx or 2xx. Each MOD cell has room for only one effect.
- **CHORD** or **CHRD** lets you hold several keys to enter notes on one
  row, skipping disabled tracks. Releasing the first participating key
  advances by the edit step. **RST** returns to the starting track.
- **TRANS**, **Transpose** or Ctrl-F9 opens the transpose editor.
  Stop playback and choose a scope. **SONG** asks for confirmation and
  visits each stored pattern once, even when several orders use it.
  **SEL.TRKS** uses the track switches on RANGE. **RANGE** uses the
  Shift-click rectangle. **CURR** limits pitch edits to the current
  instrument. Pitches crossing the three-octave MOD range wrap by an octave.
- Click each **NOTE** field and play a key to choose the two pitches.
  Esc cancels a pending choice. For **INSTR**, select an instrument in
  the status strip and click the corresponding number field. **>** replaces
  the left value with the right one, **=** swaps them, and **DEL** clears
  the left instrument and its notes while preserving effects.
- **PLAY TRANSPOSE** shifts newly triggered notes by up to 12 semitones
  in either direction during direct and split playback. This setting and
  the 70-character **TEXT** annotation last until the song is replaced or
  closed. MOD has no fields for either. Pattern edits are saved normally.
- **VOL** or Ctrl-F7 opens the mixer. Select a track, then adjust its
  level or the master level from 1 to 64. Use the buttons or type a
  value and press Return. Opening a page stops playback. With the
  pattern visible, press Return outside a field to resume playback
  and adjust levels live. Ctrl-F2 restores the PLAY page. Track and
  master levels and row marks last until you load another song or
  quit. MOD files have no fields for them.
- **Instr** opens the shared instrument page. Edit the sample name,
  volume or loop boundaries. Loop start and length use even byte counts.
  Return commits a field. **PLAY** restores the upper transport controls.
- **Sample**, **Smp. Ed.** or **SMPED** opens the waveform below the upper
  page. Drag across the signal to select a range. Use **PLAY RANGE** to
  audition it on Paula. **FREEHAND** draws into the existing sample.
  The editor supports zoom, gain ramps, reverse, clear, filter, boost,
  echo and loop adjustment. **SET** requires an even start and an even
  byte count of at least four. Undo and redo retain one waveform edit
  for the selected instrument. Edits that need more undo memory than
  is available leave the audio unchanged.
- **====** returns the lower area to the pattern. Esc closes the tools
  and restores the original editor. Esc in the main editor requests exit.
- Order edits preserve the allocated pattern count. The editor refuses
  changes that would move the start of sample data in the saved MOD.
  The tempo and speed controls affect playback only.

The 68000 player supports sample triggers, loops, Bxx, Cxx, Dxx and Fxx.
Both direct and split outputs retain the minimum playback period of 124.

| MOD effect | What happens during playback |
| --- | --- |
| 1xx, 2xx | Slide the pitch up or down. 100 and 200 hold the current pitch. |
| 3xx | Glide to the note without restarting the sample. 300 continues at the last speed. |
| 4xy, E4x | Set vibrato speed and depth. Zero nibbles keep their previous values. E4x selects the waveform and whether a new note resets its phase. |
| Axy | Slide the note volume up by x or down by y. A00 stops the slide. |
| 5xy, 6xy | Continue the glide or vibrato while sliding the volume as in Axy. |
| EAx, EBx | Raise or lower the note volume once at the start of the row. |

Regular slides and vibrato begin on the second tick. At speed one only
the fine volume adjustments take effect. Track and master gains apply
after adjusting the note level. For five to eight channels the player
tries to reserve 16,640 bytes for a shared volume table until playback
stops. If memory is tight it caches one level per voice instead. Many
simultaneous volume changes can then cause audio gaps on a 68000.

Other effects and sample finetune are preserved on disk but currently
ignored during replay. This profile does not yet include MED or XM,
resizing or recording samples, synth editing, MIDI, AHI or a windowed screen. Use the full
68020 or 68040 build for those features.

Paula plays four tracks directly through `audio.device`. Extra tracks
share outputs in pairs (1+5, 2+6, 3+7, 4+8). Only paired outputs are
resampled. Their PAL rates are about 15.6 kHz for five tracks, 7.8 kHz
for six, and 5.2 kHz for seven or eight. Each mixed voice gets half
the available amplitude. The split mixer follows the same order jumps,
pattern breaks and tempo commands as the editor. It places each trigger
at the corresponding sample in the queued audio. Live level changes
affect the next buffer that the mixer prepares. Four-channel playback
scrolls the grid.
During split playback the highlight advances through the visible rows.
When memory permits, the editor prepares the next page between audio writes
and copies it into the display with one blit.

### OctaMED controls in desktop PPUI

Use a full-size editor at least 640 pixels wide. On macOS and Linux, open
**Config → Layout → Global**, enable **OctaMED layout** and click **OK**.
At 640 pixels wide, click **>** next to Layout to reach Global. Open **CONFIG**
on the toolbar and clear the checkbox to switch back. **Classic UX** keeps
its own setting. The 320×240 editor retains its standard pages.

**Apply** saves the current settings immediately and leaves Config open.
**OK** saves and returns to the editor. **Cancel** discards changes made
since the last Apply. Layout and keyboard mode are independent.

The desktop preview shares the nine upper panels with native MUI.
PLAY, FILES, BLOCK, EDIT, INSTR, MISC, VOL, TRANS and RANGE switch in
place. FILES replaces the pattern with two scrollable lists. The left
list shows directories and files with byte sizes. The right list shows
volumes. Desktop PPUI includes Home, Root and mounted volumes under
`/Volumes` on macOS or `/media`, `/run/media` and `/mnt` on Linux.
Click a directory to open it. Select a file and choose the load command,
or double-click to use the highlighted command.
For a new file, pick a save format, click **SAVE SONG**, enter the name
in **FILE** and press Return. You can also enter the name first and
click the command. Moving focus away from the field just commits the text.
The tracker adds the selected extension when needed and asks before
replacing a file. Use a fresh name for a linked MED and choose **Current**
or **All** if the instruments can still be shared. Loading a song returns
to PLAY. **Open**, **Save**, **Save As** and the Load and Save buttons in
the instrument and sample editors use FILES in this layout. Save and Save As
use the format highlighted in FILES. Check it before confirming the filename.

To leave FILES without loading, pick an upper tool to restore the previous
lower editor, or pick **====**, **NOTES**, **SYNTH**, **SMPED** or **SLIST** to restore
the previous upper tool. Clicking FILES again keeps the current selection.
Use **SCAN** to refresh the directory.
**HELP** has a separate button.

On EDIT, choose the keypad mapping, mute tracks or pick a note, range or
block buffer into a numbered key. With OctaMED shortcuts, Ctrl+Shift+digit
picks a cell and Shift+digit writes it while editing. **ROW** auditions the
current row before moving up or down. The three pairs of advance buttons
control the row, track and field after entry. Row and track movement can
run together. A field arrow takes priority in data columns. PPUI retains
both volume digits in its eight-field grid. MUI uses seven fields.

On FILES, **INFO** controls whether a MED save includes notation, colours
and other expansion data. It starts enabled. On MISC, **PATHS ADD** uses
the sample or instrument path as its name if it fits. **REM** strips
paths when exporting MED. **H>B** switches the grid between H and B.

MED has room for 63 instruments. A new MilkyTracker song reserves 128
slots. You can save it as MED while the slots above 63 still have their
empty defaults. The exporter keeps the original instrument numbers.
If you have used a higher slot, move its data and pattern references
into slots 1–63 before exporting. A named but silent instrument still
counts as used.

On MISC, **UNDO** restores the palette from when you entered the panel.
Clearing and quitting require a separate **CONFIRM** click. Leaving the
panel cancels the choice. Confirming **CLEAR SONG ONLY** stops playback
and clears the sequence and patterns while keeping the instruments.
Workbench **OPEN**, **CLOSE** and **DEP2** are disabled on desktop PPUI.

**NOTES** opens the same staff editor as the music-symbol button in MUI.
The score stays open when changing upper tools. FILES borrows both areas.
Select another upper tool to restore the score or **====** for the pattern.

**SLIST** opens the sample library under the current tools. Choose a directory
in FILES, then select SLIST and click ADD under DIR. **>CD** saves the
index in the current directory. **>CFG** saves it beside the tracker settings.

**SMPED** opens the shared sample page in PPUI and native MUI. Select a
sample or a hybrid instrument. Use **SYNTH** for pure synth waveforms.
Drag across the trace or enter the first and last sample numbers, starting
at zero. Both endpoints are included. **RANGE ALL** selects the visible
part. **SHOW RANGE** zooms to the selection and moves the cursor to its
start. **SHOW ALL** restores the whole waveform. **FREEHAND** limits the
view to 640 samples. Drag to draw the waveform. You can reverse direction
to redraw part of a stroke. MilkyTracker fills gaps between pointer
positions and applies the edit when you release the button. **UNDO**
reverts the whole stroke.

* **CLEAR** silences the range. **DEL** removes it and keeps the clipboard.
  **CUT** copies and removes the range. **PASTE** inserts at its start.
  **MIX** averages the selection with the clipboard. **DEL CB** empties it.
* **CH.VOL.** applies the starting and ending gain percentages. Set them
  equal for constant gain. **FILT** and **BOOST** use depth and phase.
  **ECHO** uses a delay in samples, a gain decrement in 256ths and a
  repeat count. A decrement of zero spaces the gain steps evenly.
* **NOISE** adds noise to the selected audio. The level beside it starts
  at 20. Select at least two points. As in v4, the last point stays
  unchanged. Use **UNDO** to restore the original or **REDO** to recover
  the same noise.
* **R>SY** copies the start of the range to the right-hand work wave in
  **SYNTH**. The copy is 2 to 128 points long, rounded down to an even
  length. A single cursor copies two points, padding with silence at
  the end of the sample. For 16-bit audio the copy uses the high byte.
  Select a synth wave of the same length and press **<COPY** to replace
  it, or use **PASTE** to overwrite points in an existing wave at the
  range start. You can switch instruments before applying the copy.
* **PITCH** sets the Paula period for **PLAY DISPLAY** and **PLAY RANGE**.
  **DEST** sets the target period. Both start at 428. Enter a period
  from 113 to 999, or click the note beside the field and press a note
  key from C-1 to B-3. Smaller periods play faster.
* **CHANGE RATE** resamples the whole sample using DEST divided by PITCH.
  **+ OCT** halves its length and **- OCT** doubles it. These operations
  scale loop points in Paula words, preserve the instrument tuning and
  support undo. As in v4, the output must contain 2 to 131,070 samples.
* **SET** uses the selection as the loop. **GET** selects the loop.
  Select **S** or **E** to adjust one endpoint. The single arrows move
  two sample positions. **<0** and **0>** search in that direction
  for a zero-valued sample in two-position steps.
* **BUFF SIZE** sets the length in sample points, from 2 to 131,072.
  An empty slot gets a silent buffer. For existing audio press **C** to
  clear it, **R** to retain it or **Esc** to cancel. Retaining audio
  trims the end or pads it with silence. As in v4, shortening a sample
  removes its loop even when both loop points would still fit. Retaining
  the same size or growing the sample preserves the loop. Clearing the
  buffer removes the loop. Undo restores the previous audio and loop.
* **MONITOR** shows the incoming waveform without changing the sample
  or sending the input to the speakers. Click either mouse button to exit.
* **RECORD** arms the input. Left-click to start at the beginning of the
  buffer. Right-click before starting to cancel or during recording to keep
  the take and leave the rest of the sample intact. Recording ends when
  the buffer fills. **Esc** discards a take in progress. **UNDO** restores
  the previous audio and selection. **PITCH** sets the recording rate.
  The default period of 428 gives about 8,287 Hz.
* **LOAD** and **SAVE** open FILES for samples. **Shift+SMPED** opens
  the platform’s existing sample tools.
  **====** returns to the pattern.

On AmigaOS 3.x, select a recording-capable device and input for unit 0
in AHI preferences. Recording uses ahi.device V4 or newer. When the device
reports half-duplex operation, MilkyTracker releases its stereo output,
retries the input once and reopens output after capture. Other applications
and hybrid playback can still hold the hardware exclusively. A parallel-port
sampler is not supported. On macOS, allow microphone access when prompted.
Linux and the PPC SDL builds use the default SDL input (SDL 2.0.5 or
newer). If the device fails or stops delivering data for three seconds,
the editor discards the take and keeps the original sample.

**SYNTH** replaces the pattern with the live MED waveform and command
tables in both PPUI and native MUI. Select a synth instrument, choose
a waveform on the left and use the right side as a work buffer. Enable
**E** to edit the [VOL and WF command tables](#med-command-tables).
Return inserts a step and Delete removes it.
**Shift+SYNTH** opens the combined MilkySynth and MED editor. For an
instrument without a live program, the left panel offers that editor and
the SYNTH and HYBRID conversion options. **====** returns to the grid.

The desktop pattern uses the same track banks, dividers and click targets
as the native grid. **MISC → NO16** limits wide blocks to
eight visible tracks at a time. **MOUSE2** switches between cursor and mute.
Shift-click selects a range. E1–E3 control the history, meters and traces.
The OctaMED layout hides the normal scope strip. Switching back restores
your scope preference. With one tab, PPUI fits 15 rows at 640×256 and
41 rows at 640×480. The status strip and history meters stay visible
across lower pages when the area below the toolbar is at least 179 pixels
high. The two volume digits remain editable and show their command in
the active cell.

In PPUI, click **TOOLS** beside **CONFIG** for file shortcuts, playback
mode, advanced editing, optimization, About, instruments and Help.
**BACK** restores the previous toolbar. The pattern or waveform stays
in place while you switch.

In **PLAY**, the left list follows the song sequence. Its centre row is
the selected position. Moving through it leaves the block in the editor
unchanged. The counters underneath show the position starting at 1 and
the block starting at 0. For example, `0002/0005 000/003` means position
2 of 5 with block 0 open out of blocks 0 to 3.

**INS** inserts block 0 before the selection. **INS↓** inserts the block
open in the editor. Both select the new position. **DEL** removes it.
**+** and **−** change which existing block that position plays. Move one
step past the last entry to append a zero with **+** or shorten the song
with **−**. In PPUI, **TOOLS → PREV BLOCK** and **NEXT BLOCK** change
the edited block. The right end of the status strip shows the current song
and total for a linked MED collection.

The two PLAY sliders use the full checkerboard tracks. Drag a handle
to change the value, or click the track on either side to move one step.
The arrows beside each track also move one step. In MED **BPM** mode
the second value is rows per beat. In **SPD** mode it is ticks per row,
displayed in hexadecimal. Switching back restores the song's beat grouping.

The four-colour MilkyTracker welcome page opens inside the editor.
Click the grid or Continue to dismiss it. About reopens it. The splash
preference and SDL's `-nosplash` option also apply to this page.

**MISC → PTKEY** enables the [ProTracker keys](#protracker-keys) on the
pattern grid. **SAVE PREFS** stores the MISC switches, keypad settings,
spacing, edit directions, row audition and PLAY effects in the tracker
config. Config saves the layout and edit mode independently.
DEP2 and Workbench controls apply only to native Amiga screens.

Two independent choices work in either desktop layout.

* **Config → Misc. → Edit mode → OctaMED v4** selects the MED keyboard.
  Space stops, Shift+Space continues the song, Alt+Space continues the block,
  Shift+Alt+Space starts the song and Ctrl+Space plays the block.
  Ctrl+Shift+Space [resets MIDI effects](#reset-midi-effects).
  Escape toggles entry. F1–F5 select octave pairs, F6–F10 jump to positions
  in the block. Shift+Up/Down selects blocks and Shift+Left/Right changes
  instruments. Unassigned keys retain the FastTracker editing bindings.
  In the OctaMED layout, F1–F5 select the same lower octaves as EDIT 1–5
  for samples. With a MIDI output channel assigned, F1 steps through
  3 → 2 → 1, F2–F4 select 4–6 and F5 steps through 7 → 8 → 9.
  Incoming MIDI notes and on-screen piano keys keep their own pitch.
* **Quick Options → Playback mode → OctaMED v4** selects the PAL period
  table. Use **TOOLS → PLAY MODE** in PPUI's OctaMED layout. Classic MED songs select
  this mode automatically unless **Keep settings** is on. The song still
  determines which MED commands, samples and synth programs play.

Both PPUI layouts use the colours from Config, including the pattern
fields, cursor, selection, track dividers and history band. A MED with
embedded colours temporarily overrides that theme in both layouts.
Switching songs restores your colours. Config still edits your personal
theme while a themed song is open.

### Editing MED colours

Open **MISC** in the OctaMED layout. In the standard layout choose
**Pattern → Misc**, or **Song → Patn. → Misc** at 320×240. Click one
of the eight swatches and use the red, green and blue sliders. Each
component ranges from 0 to F. The standard dialog shows the selected
colour's role and RGB value.

The swatches initially show the song palette or the nearest four-bit
RGB values for the current theme. Changes apply immediately to the
document. **Reset colors** (RES) loads the original OctaMED palette.
**Undo colors** (UNDO) restores all eight colours from when you opened
the panel. If the song had no palette, Undo restores the link to your
theme. Native MUI uses the song palette on private screens and requests
available pens on Workbench.

The standard dialog also offers three file options shared with classic
FILES and MISC. **Info** starts enabled. Leave it on to save the palette,
instrument names and other expansion data in MED files. Turning it off
omits that information from exports. **Add paths** uses the loaded
instrument or sample path as its name when it fits in 22 characters.
**Strip paths** removes directories and drive prefixes from exported
instrument names while keeping the names in the editor.

### Standard editor preferences

In **Pattern → Misc** (or **Song → Patn. → Misc** at 320×240),
**PTKEY** enables the [ProTracker keys](#protracker-keys) over your selected
shortcut mode. **H>B** displays B in the pattern grid. Turn it off to
display H for the same pitch.

**MOUSE2** starts enabled and keeps the editor's usual mouse behaviour.
Turn it off to mute or unmute a track by clicking its pattern cells.
Shift-click still selects a range. On PPUI, **NO16** limits the grid to
eight visible tracks. Scroll horizontally to reach the rest. All tracks
keep playing. The standard MUI grid already shows at most seven tracks.

On native MUI, **DEP2** selects a four-colour private screen after you
save preferences and restart in fullscreen. The MED file keeps its full
palette. **WB Open** opens Workbench. **WB Close** asks for confirmation
before trying to close it. Both commands require a private screen.

**Save prefs** closes the dialog and saves the keyboard, note spelling,
grid and screen options, path switches, spacing and EDIT settings. The standard and OctaMED layouts
keep separate editor preferences. PPUI stores them in the tracker config.
Native MUI uses `ENVARC:milkytracker-standard.prefs` for standard mode.
The **Info** export switch lasts for the session. Save the MED file with
Info enabled to keep the song's colours.

**Optimize** opens the tracker's optimization tools. For **Clear all**,
**Song only** or **Quit**, select one action and press **Confirm**.
Selecting it again or closing Misc cancels the choice. **Song only**
clears the order list and patterns while keeping the instruments, samples
and song settings. **Clear all** starts a blank XM in the standard layout
or a four-track MED in the OctaMED layout. Both clear operations stop
playback and return to the first instrument and row.

### Optional MUI interfaces

Each Amiga display backend has two independent build options,
`AMIGA_MUI` and `AMIGA_MUI_OCTAMED`. Both default to ON when CMake finds
the SDK. Set either or both to OFF to omit them. Use `AMIGA_FRONTEND=NATIVE`
for a 68k build without MUI. The `MUI` frontend preset needs standard MUI.
An explicit MUI request requires muimaster.library v19 or newer. If the
requested interface cannot open, the program exits. Run the native build
without either switch to use PPUI.

| Interface | AmigaOS 3.x | PPC SDL |
| --- | --- | --- |
| Standard | `MilkyTracker MUI Work:Modules/Fairlight` | `MilkyTracker -mui` |
| Classic | `MilkyTracker OCTAMED Work:Modules/Fairlight` | `MilkyTracker -octamed` |

Both choices default to a dedicated native screen on 68k. Add `WINDOWED`
to use the public screen. MUI provides scrollbars on small desktops and
uses the available desktop colours. Both modes bypass SDL video, RTG
initialization and PPUI. They use the same ModuleEditor and PlayerMaster as
the regular tracker. Supplying a module on the command line starts playback.
Run `MilkyTracker SETUP MUI` for the native display, audio and mixer selector.
Plain `SETUP` uses the original GadTools selector on the native build.

On 68k, standard MUI and native planar PPUI default to 640×256
non-interlaced, with the full toolbar and a 24-pixel scope strip.
Use `SMALL` to select the 320×240 editor. The five buttons at the bottom select Main, Song, Ins., Scopes
and Jam. The editor uses one document at a time. In MUI the lower panel
uses native page groups. Click Flip on the Ins. page to switch between
instruments and samples.

In either backend, press **Exp.** below **Help** to open the typing
keyboard. **Shrink** returns to the hexadecimal keypad. To rename a
song, select **Song**, activate its title field and type. **Sh** shifts
the next character. **Cap** stays on until pressed again and also
changes digits and punctuation. Press **Ret** to accept the title.

With the pattern editor active, the Z and Q rows play two octaves at
the selected keyboard octave. With OctaMED shortcuts enabled, **A**
and **Ret** enter a hold and the arrow key labelled **->** acts as Tab.

The small editor's piano covers C-0 through B-7. In MUI the native
buttons start at C-4. Use the scrollbar below the keys to move by an
octave. The upper buttons marked **#** play the sharps between the
white keys below. The regular keyboard and Jam remember their own
scroll positions. On Jam, press **=** for two octaves and more pattern
rows, then **+** for one octave with larger keys.

Press a key to audition it, enable **Rec** for step entry, or Shift-click
**Play Sng** or **Pat** to record while playing. Releasing a held key
records a key-off when that recording option is enabled. The physical
keyboard's octave setting leaves the piano pitches unchanged.

Use `INTERLACED` to select the 640×480 editor. TrackerLayout supplies
control IDs and dimensions to separate PPUI and MUI implementations.
At this size both use the saved CLASSIC preference to select
the compact or older MilkyTracker toolbar. This is separate from the
OCTAMED switch. The Amiga editor uses the space below the toolbar for
the pattern grid. MUI creates native buttons, lists, strings and a
horizontal scrollbar for channels. Each numbered scope is a clickable
MUI Area that toggles mute. The pattern Area uses graphics.library ClipBlit
on the text plane, keeping the cursor and dividers stationary.

Config adjusts shortcuts, octave, row step, follow and wrapping for the session.
Help opens the built-in manual. Instr edits the instrument name, fadeout
and autovibrato. Sample edits the name, volume, pan, finetune and loop type.
Use Synth in either editor to open the synthesizer explicitly. These native
sections cover a subset of the desktop controls.

In standard MUI, Title, Time and Peak switch the song display. Time can
estimate duration using the tracker replayer. Peak shows native left and
right gauges estimated from channel levels and panning, including DMA
voices. These are activity indicators and cannot measure clipping at the
physical outputs. Use = to expand the order list. The vertical F beside
the tempo controls switches to octave, step and main volume.

In standard PPUI and MUI, click the instrument heading to toggle writing
the instrument number with each note. Use **+** to add an instrument.
**−** asks before removing the last slot, regardless of which instrument
is selected. On the small **Ins.** page, **Flip** switches between the
instrument and sample lists. The adjacent **Add** and **Sub** controls
change the song channel count in pairs.

To alternate instruments, select the first instrument, press **%**, then
select the other end of the range. The **?** means the editor is waiting
for that second selection. The range can be selected in either direction.
For example, selecting 03 and then 01 plays and records 01, 02, 03, 01
and so on. Press **%** again to cancel or stop rotation. Each song tab
has its own range. The song stores the instrument numbers you enter.

In the standard order panel, the wide **Ins.** or **Add** button repeats
the selected order. Both entries point to the same pattern. The narrow
**Seq** or **Add** button selects the pattern number after the highest one
in the sequence. That pattern can already exist outside the sequence.
**Cln** or **Dup** makes an independent copy after the last stored pattern,
including its MED track count, command pages and line marks. The selection
stays put if there is no room. Shortening a song moves an out-of-range
Repeat position to the last remaining order.

In the OctaMED layout the order cursor can move one line past the last
entry. On that blank line, + appends a reference to block zero and −
shortens the sequence, keeping at least one entry. **INS** inserts block
zero and **INS↓** inserts the block open in the editor.

Adv. Edit remaps instrument numbers. Transpose accepts a semitone offset,
note range and optional instrument filter. Select track, pattern or whole
song in either dialog. Track and pattern changes support Ctrl-Z. Whole-song
operations clear pattern undo. Optimize counts and removes unused patterns
and renumbers the order list. It leaves samples and instruments alone.
In classic MUI use RANGE, TRANS and MISC → OPTIMIZE.

Opening these editing tools stops playback to keep the target fixed.
The native file requester, file transfers, duration estimate and destructive
confirmations also stop playback, including when you cancel. The 68k
hybrid driver stops both DMA and the AHI card during blocking operations.
Use Pos or CONT. SONG to play from the cursor again.

In standard MUI use Load or Ctrl-O to load and Ctrl-S to save. Both open an Amiga
ASL requester on the editor screen. Use the filename extension to choose
MED, MOD or XM. The default is XM. The sample list has its own Load, Save
and Clear buttons. Loading a multichannel sample mixes it down to mono.
Save as .iff or .8svx for IFF, or use .wav for WAV.

Classic mode uses a 640×256 high-resolution screen. With no module it
opens on an in-app MilkyTracker welcome page. The title, transport,
channel switches, pattern and meters stay on the same screen. Ctrl-Q quits.
In classic mode Ctrl-O, Ctrl-S and the editors' Load and Save buttons open
FILES with a fresh filename field. Enter or a double-click uses the highlighted
operation. SAVE INSTR writes XI. In the SMP box, select WAV or IFF before
pressing SAVE. The selected format determines the extension. IFF also
accepts a filename ending in .8svx.
Existing files require confirmation. UP opens the parent directory and SCAN
refreshes the file and volume lists. Hold a scrollbar arrow to repeat.

#### Editing the score

In the standard layout, click **Score** beside **CHRD** in the pattern
panel. At 320×240, open **Song** first. The adjacent **\*** and **/**
buttons expand and shrink the pattern. Opening Score stops playback.

With **Edit** off, click a staff column to move the pattern cursor.
Use **<** and **>** to move by a bar, or by four rows on a narrow screen.
To enter notes, choose a **Track**, turn on **Edit**, choose a length
under **Note** or **Rest** and click the staff. Shift-click lengths to
combine them. **Close** applies the numeric fields. Escape closes without
applying pending field changes. Edits already made stay in the pattern.

In the OctaMED layout, the music-symbol button below ==== opens the
notation editor. Click ==== to return to the tracker grid. Both layouts
use the same pattern, notation settings and undo history.

* Select a PSET (1–5). SHOW and GHOST control the parts visible on the
  staff. SEL. TRACK selects the part to edit and ghosts the other visible
  parts. Ghost notes use alternating pixels so a solid note underneath
  stays visible. CLR clears this preset. These controls cover tracks 0–15.
* When several parts start on the same row, the staff draws the highest
  played pitch first, before applying each instrument's display transpose.
  As in OctaMED v4, a short note close to the one above it can appear as
  a quarter note to avoid overlapping flags. Its recorded length and
  playback stay the same.
* Choose 3/4 or 4/4 for bars of 12 or 16 rows. SIG changes the number
  of sharps or flats. T changes the current instrument's written pitch
  by up to 24 semitones. HIDE hides it from the score. NUM shows changes
  of instrument on the selected track. These settings leave playback alone.
* Horizontal ties join parts of a sustained note within a bar and across
  bar lines in the same block. A 15-row note, for example, appears as
  a dotted half tied to a dotted eighth. The tie adds no pattern events.
  A new note or a cut ends the previous note. For an instrument with
  Hold, continue the sound with an instrument number on each additional
  row. The staff folds outlying pitches into a visible octave.
* Stop playback, select a track and enable E to write notes on the staff.
  Without E, a click moves the row cursor. Choose a note or rest length
  from whole to sixteenth. Shift-click combines lengths. A note replaces
  notes within its duration on the selected track, keeping other effects.
  A rest stops sound until the next note. INS shifts the track down
  before writing. DEL removes the event and closes the gap.
* Enable SAVE on the notation panel to include the
  notation settings in a MED. Keep INFO enabled on FILES. Loading a MED with notation data enables
  SAVE automatically. Other file formats omit these settings.

#### Printing from the staff

1. In the standard layout, open **Score**. Choose the output file when
   prompted after clicking **Print**. In the OctaMED layout, choose a
   drawer and type an output name in FILES. Click PLAY to leave FILES
   without opening the file. Open NOTES if needed.
2. Select **NOTES** for printable staff notation or **TEXT** for pattern
   rows. **HEADER** adds the song title, instruments, tempo, levels and
   sequence. You can also print the header by itself.
3. Keep **ALL** selected for every block, or turn it off and enter the
   first and last block numbers under **BLKS**. Both ends are included.
   The listing follows block numbers, so repeated orders print only once.
   **FFEED** separates the header and blocks onto new pages.
4. Leave **>FILE** selected and click **PRINT**. NOTES adds `.html` to
   the filename and uses the same staff settings as the editor. Open it
   in a browser to print or save a PDF. TEXT and header-only exports
   use `.txt`. The tracker asks before replacing an existing file.

On Amiga, turn off **>FILE** to send text to `PRT:` after confirmation.
Graphical scores currently require file output. In native MUI, PRINT
stops playback before writing. Use CONT. SONG to resume.

#### Sample library

In the **standard layout**, click **SLIST** beside **MIDI**. On the
320×240 editor, select **Ins.** first. Choose the destination instrument
before opening the dialog. **Add dir** opens the native drawer requester
in MUI. In PPUI it scans the current Disk Op. directory, including samples
hidden by the file filter. Close the dialog with Escape or **Close**.

In the **OctaMED layout**, choose a drawer in FILES, then select **SLIST**
and **DIR ADD**. The library stays open below the current tools while
you switch upper panels. Click **====** to return to the pattern.

With OctaMED shortcuts enabled in either layout, hold Alt and use numeric
keypad 8/2 to scroll one name up/down, 9/3 to move five names or 7/1
to jump to the top/bottom. Scrolling leaves the current instrument alone.

* Select a drawer on the right, then a sample or XI instrument on the left
  to load it into the current slot. Use FILES for raw PCM.
* NAME ADD indexes the current instrument name. NAME DEL and DIR DEL
  remove the next selected entry from the index. FILE DELETE asks before
  deleting the selected file on disk.
* SAVE INST exports an XI instrument to the active drawer. SAVE ALL exports
  non-empty instruments with their slot numbers and skips existing files.
* SLIST reads `MED_paths` from the current directory, falling back to
  `S:MED_paths` on Amiga or the tracker configuration directory on desktop.
  Save edits with >CD or with >S: on Amiga and >CFG on desktop. A sample entry
  can include `::start/length` in bytes for a forward loop.
* Select a MIDI entry such as `Lead::M2/11` to name the current instrument
  Lead and set its MIDI output to channel 2, preset 11. Use channels 1–16
  and presets 1–128. Preset 0 leaves the device's current patch alone.
  An empty slot becomes a MIDI instrument. An existing sample or synth
  stays in the slot for hybrid playback. The input channel is unchanged.
* NAME ADD writes the MIDI suffix when an output channel is set, even
  when the sample also loops. The index stores one suffix per entry.
  MIDI entries need no file. Use NAME DEL to remove them from the index.
  FILE DELETE ignores them.

| Classic control | Action |
| --- | --- |
| FILES | Browse directories, devices and assigns. Choose a file and LOAD SONG or enter a name, choose MED, XM, TMM or MOD and SAVE SONG |
| PLAY SONG, PLAY BLOCK, CONT., STOP | Start, resume or stop song or pattern playback |
| D | Start PLAY BLOCK at the current row |
| E1 | Show note activity at the bottom. The left 31 bars are instruments and the right 43 are pitches |
| E2 | Show vertical volume meters over the first four visible tracks |
| E3 | Show four waveform traces in four-voice mode. Split playback suppresses the traces |
| Order arrows, +/−, INS, DEL, INSv | Move the sequence cursor, change its block, insert zero, delete or insert the edited block |
| BPM / SPD | Switch between beat timing and the original speed scale. The left value stays the same. The right slider recalls its own value for each mode |
| Tempo sliders | Adjust tempo and lines per beat in MED BPM mode, otherwise tempo and ticks per line |
| CH.MODE, HQ | Select the classic 4–8 voice Paula mode or toggle higher split sample rate while stopped |
| Octave pair, E, SP, CHRD | Cycle the octave pair, toggle editing, toggle the row step or advance across tracks while entering a chord |
| Channel switches | Mute individual tracks. The first row controls tracks 0–7, the second 8–F |
| BLOCK → TRKS | Set this block to 4, 8, 12 or 16 tracks. The channel switches, cursor and RANGE selection follow this width. Reducing the width asks before deleting populated cells |
| VOL | Select a track in the two rows of eight levels. The left field changes that track, the right field changes the whole song. Type a level and press Return, or use single arrows for one step and double arrows for ten |
| MISC | Pick one of eight colours and adjust the RGB sliders. RES restores defaults. UNDO restores the colours from when you entered MISC |
| MISC → H>B | Show B in note names. Switch it off for H |
| MISC → NO16 | Show wide blocks in banks of eight tracks. All tracks keep playing |
| MISC → MOUSE2 | Click in the pattern to move the cursor. Switch it off for click-to-mute. Shift-click selects a range in either mode |
| MISC → PATHS | ADD uses the path as the instrument name on sample or instrument load if it fits 22 characters. REM drops Amiga drive and directory prefixes from instrument names on MED export |
| MISC → WB | Open or close Workbench from a private screen. CLOSE asks first |
| MISC → CLEAR SONG ONLY | Select this and then CONFIRM to clear the sequence and patterns while keeping the instruments. CLEAR ALL starts a blank four-track MED document. QUIT checks for unsaved work |
| FILES → INFO | Include the palette, title and instrument names on MED export. Off omits them and preserves playback data |
| FILTER | Switch the song's initial low-pass filter setting. With edit mode enabled and playback stopped, Shift-click to write that setting at the cursor as FF8 (off) or FF9 (on) |
| STS | Use Soundtracker slide timing. Turn it off to begin slides on the first tick of each row |
| HEX, DEC | Display and save MED Cxx volume commands in hexadecimal or packed decimal |
| BLOCK → TRK, BLK | Cut, copy, paste or swap an entire track or block starting at row zero. Both use the same buffer. FREE BUF releases it |
| BLOCK → INS.TR, DEL.TR | Shift tracks right or left at the cursor. The block keeps its width |
| BLOCK → LINES | Type a length and press Return, or use the single and double arrows to step by 1 or 10. The editor supports 1–256 rows |
| BLOCK → EXPAND, SHRINK | Set a factor of 2–99 with Return. Shrink requires an exact division |
| BLOCK → INS.L, DEL.L | Insert or remove the current row and change the block length. Changing length clears row highlights |
| BLOCK → 1, 2, 3, 4, 8, 16, 0 | Toggle highlights every N rows starting at zero. Zero clears them. MED saves these per block |
| BLOCK → APPEND, INSERT | Add an empty block at the end or before this block. DF uses 64 rows and 4 or 8 tracks. Neither adds a sequence entry |
| BLOCK → REMOVE LAST, DELETE BLK | Remove the last block or the current one. At least one block must remain |
| BLOCK → SPLIT, JOIN | Split before the cursor row, or append the following block and remove it. Sequence references follow the original block on split |
| EDIT → TRK ON | Toggle individual tracks or use SET and CLR for the visible bank. The channel switches in the status strip follow these changes |
| EDIT → KEYPAD | In MEDKEYS mode select track toggling or instrument selection. MAP2 switches to numeric keypad order |
| EDIT → OCTAVE | Choose the lower octave (1–9). The pair in the status strip cycles through the same values. High MED notes fold down by octaves to fit the replayer |
| EDIT → ADV. | The speaker auditions the row before moving up or down. Vertical arrows control row advance, double arrows change tracks and single arrows move between fields |
| EDIT → EDIT ON, SPC | Toggle note entry and automatic spacing. Enter a spacing of 1–16 and press Return. With SPC off, vertical advance moves one row |
| EDIT → SPACE=DEL | In MEDKEYS mode use Space to erase a note when stopped. During playback Space still stops |
| EDIT → PICK | NOTE captures the current cell. Shift-click a second cell to select a rectangle, then use RANGE to capture it. BUF takes a copy of the BLOCK clipboard |
| EDIT → CLR | Clear the selected programmed key. The arrows cycle through keys 0–9. L.ALT and R.ALT select effect modifiers |
| INSTR | Select the first, previous, next, last or last populated instrument. Edit the name and press Return to apply |
| INSTR → TRANSPOSE, FINETUNE | Step in semitones or sixteenths of a semitone. Hold a button to repeat. Shift-click transpose for an octave |
| INSTR → LEN, REP, RPL | Read sample length, set loop start and set repeat length in sample frames. Zero repeat length disables looping |
| INSTR → HLD, DEC | Set MED Hold and Decay (0–127) even if the loaded sample has Hold disabled. An active custom envelope is protected |
| INSTR → VOL | Set sample volume from 0 to 64. The display shows decimal and hexadecimal values |
| INSTR → SAMPLE | Open the sample editor for the selected slot |
| INSTR → SYNTH, HYBRID | Edit a live MED program. SYNTH requires a fully looped even-length 8-bit waveform. HYBRID accepts PCM as wave zero. Apply commits the change |
| SMPED in the right menu | Open the [shared sample page](#octamed-controls-in-desktop-ppui) below the tools. Shift-click opens the existing sample editor |
| SYNTH in the right menu | Show the live MED waveform and command tables below the tools. Shift-click opens the shared MilkySynth and MED editor |

The classic pattern shows 15 rows with the cursor on the eighth. On the
private planar screen the text scrolls underneath the fixed channel labels.
In a Workbench window, the completed pattern is blitted from a bitmap.
The grid and history areas supply their own backgrounds so MUI can update
them without a separate erase pass.
Click a row in any track to move there. Classic instrument numbers use
base 32, so instrument 31 is 0V and 32 is 10. The SPD readout shows ticks
in hexadecimal. BPM displays lines per beat in decimal.

FILTER, STS and the volume base are song settings. They survive a MED save
even with INFO disabled. Playback commands FF8 and FF9 change the live filter
without overwriting its initial state. The physical low-pass filter affects
Paula outputs only, including the split mixer and the hardware tracks in
hybrid mode. A separate AHI card bypasses it.

Use Ctrl-F1 through Ctrl-F7 for FILES, PLAY, INSTR, BLOCK, EDIT, MISC and VOL.
Ctrl-F8 opens MIDI sync and Ableton Link.
The VOL page follows the visible bank of 16 tracks. Track numbers are
decimal. The left field shows the selected track’s level and the right
field shows the master level. Enter a value from 1 to 64 or hold an
arrow to repeat a change of one or ten. Adjustments take effect on the
next player tick. The mixer has per-track levels for tracks 0–63.
For higher banks, the master controls remain available. MED saves include these
levels even when INFO is off. Classic MMD0 and MMD1 songs retain all 16
levels, including unused tracks. SoundStudio saves one per song track.
For the volume of a single sample use INSTR instead.

With OctaMED shortcuts, Ctrl-F9 opens **TRANS** in either layout. In the
standard layout choose **Pattern → Trans** or, at 320×240, **Song → Patn. → Trans**.
The regular MilkyTracker Transpose tool remains on its original button.

PLAY TRANSPOSE changes playback by up to one octave
either way. Drag the slider, click its rail for one semitone or hold an
arrow to repeat. The signed value leaves pattern cells intact. MED saves it,
XM applies it to sample tuning and MOD applies it to pattern pitches.
The half-step and octave buttons edit notes directly. SONG visits every
pattern once and asks for confirmation. BLOCK and TRACK use the current
pattern. SEL.TRKS uses the checked tracks on the RANGE page across all
rows of this pattern. RANGE uses the selected rectangle. CURR limits pitch
edits to notes with the current instrument number.

Click a NOTE box and play a note on the keyboard to set it. Click the
same box again to cancel. In the classic layout with OctaMED shortcuts,
Escape toggles note entry and leaves the box armed. In the standard dialog
Escape cancels the pick, then closes the dialog on a second press.
Use the **From** and **To** steppers to set instrument numbers while the
dialog is open. Click a number to copy the currently selected instrument.
**Replace ID**, **Swap ID** and **Delete notes** use these numbers.

In the classic layout, to fill an
INSTR box, select an instrument and click the box. The single arrow replaces
the left value with the right one. The double arrow exchanges them. DEL
clears notes and instrument numbers matching the left instrument and keeps
the effects. Press Return in TEXT to set the song annotation (70 characters
in this field). Enable INFO on FILES to include the annotation in a MED save.

Ctrl-F10 opens **RANGE** in both layouts with OctaMED shortcuts.
In the standard layout, you can also open **Pattern → Range** with
any shortcut scheme. At 320×240, choose **Song → Patn. → Range**.
Drag a selection in standard PPUI. In native MUI or the classic layout,
Shift-click a cell to select a rectangle from the cursor. RANGE edits
whole cells, including their effects. You can also select an entire
track or block in the dialog.

The standard dialog shows the selected rows and tracks. Its 16 switches
cover the bank containing the cursor. Choose **Apply settings** to keep
the switches, chord options and echo values, or run a command to apply
them and close the dialog. **Close** discards pending settings.

CUT and COPY share the
BLOCK clipboard. PASTE starts at the cursor. PASTE SELECT distributes the
copied columns over enabled tracks from the cursor to the end of the block.
SET and CLR enable or disable all sixteen switches in the visible bank.
The track mask is independent of mute. CANCEL drops the rectangle. CLEAR
erases its contents. SPREAD moves successive rows of its leftmost track
across two, three or four adjacent tracks.

With editing on, NOTE ECHO repeats notes in the rectangle every DIST rows,
halving the volume on each repeat until it falls below MIN or hits an
occupied cell. SLIDE 1 (Amiga-T without Shift) creates a tone portamento
between the previous note and the next note at or after the cursor.
SLIDE 2 (Shift-Amiga-T) uses up or down commands from the cursor to the
row before the next note. VOL (Shift-Amiga-O) interpolates between volume
commands. These shortcuts require MEDKEYS.

To enter a chord, stop playback, enable editing and turn on **CHRD**.
In the standard layout, look beside the pattern size controls. At
320×240, open the **Song** page first. In the OctaMED layout, use
**CHRD** on the status strip or **CHORD** on RANGE.

Enter notes with the computer keyboard or MIDI. No input map is required.
Each note moves to the next track on the same row. The first release
advances the row by the current spacing and returns to the starting
track. Releasing the remaining notes leaves the cursor in place.
RANGE selects the participating tracks independently of channel mutes.
Turn **RST** off there to stay on the next track. In the standard layout
the switch is called **Reset**.

The sequence cursor can move one step past the last order. At this blank
entry, + appends a zero and − removes the last order. Ctrl with numeric
keypad 7, 8, 2 and 1 moves to first, previous, next and last. Use Ctrl
with keypad 4 and 6 for − and +, 0 to insert zero, 5 to insert the
edited block and the decimal key to delete.

Click the MilkyTracker title for the in-app welcome page.
On MISC, clicking an armed CLEAR or QUIT button again cancels it. Leaving
the page also cancels it. OPTIMIZE opens the tracker’s optimization tools.
MilkyTracker opens the native editor dialogs on demand.

SAVE PREFS stores classic options, shortcuts, octave, spacing, advance
directions, keypad mode and PLAY effects in `ENVARC:milkytracker-classic.prefs`.
Programmed notes last for the session. Song colours travel with MED files.
For a four-colour private screen, enable DEP2, save preferences and restart
in fullscreen. The default private screen uses four bitplanes for the
eight song colours and meter gradients. Windowed mode uses Workbench pens.

### ProTracker keys

PTKEY enables a ProTracker keyboard overlay. Space stops playback or toggles
editing while stopped. Tab and Shift-Tab move between tracks. Shift-Left
and Shift-Right go to the next and previous order. Left Alt with Left or
Right changes blocks. Shift-F3 through F5 cut, copy and paste tracks.
Alt-F3 through F5 do the same for blocks. Tap right Alt to continue the
song, right Amiga to play the block or right Shift to record in the block.
Transport taps act on release so modifier chords remain usable.
On Linux, use the right Super key for right Amiga. On macOS, use right
Command for right Amiga and right Option for right Alt. Desktop or window
manager shortcuts may intercept these keys, especially Alt-F4.

### Optional OctaMED shortcuts

In either native MUI layout, open Configuration, set Shortcuts to OctaMED
and choose Apply. Choose MilkyTracker to switch back. The setting lasts
for the session unless saved with **Pattern → Misc → Save prefs** in
standard mode or **MISC → SAVE PREFS** in the OctaMED layout.
To start in this mode use `MilkyTracker OCTAMED MEDKEYS`
or `MilkyTracker MUI MEDKEYS` on 68k. On PPC add `-medkeys` to `-mui`
or `-octamed`. PPUI has a separate [edit mode](#octamed-controls-in-desktop-ppui).

In the desktop pattern editor, use **Ctrl** on Linux or **left Command**
on macOS for the Amiga letter shortcuts below. With OctaMED shortcuts
enabled, the letter shortcuts work in either layout. In the standard
layout, Amiga-I opens the compact instrument editor. With any shortcut
scheme choose **Pattern → Instr** or **Song → Patn. → Instr** at 320×240.
Use Tab and Shift-Tab to move between fields. Return applies the changes.
Shift-Amiga-I clears the name immediately, so cancelling only discards
what you typed afterwards.

Samples and MED hybrids have loop start and length fields. Pure MED
synths skip these fields. Empty slots show only the name. Pitch uses
MilkyTracker's range of −48 to 71 semitones, finetune accepts −8 to 7,
and volume accepts 0 to 64. Hold and Decay accept 0 to 127 for instrument
slots 1–63. If a custom volume envelope prevents the change, the dialog
stays open and leaves the other fields unapplied. Editing the name alone
preserves the full precision of the stored tuning and volume.

**Cut and copy take the entire track** from
row zero, even when the cursor is partway down the pattern. Add Shift
for the whole block. The keyboard, PTKEY and BLOCK buttons share one
clipboard across layout changes. You can copy during playback. Stop
before cutting or pasting.

| Keys | Action |
| --- | --- |
| Space, Shift-Space, Alt-Space | Stop, continue song, continue block |
| Amiga-P or Shift-Alt-Space, Amiga-Space | Play song, play block |
| Ctrl-Space in MUI, Ctrl-Shift-Space in PPUI | [Reset MIDI effects](#reset-midi-effects) on all 16 output channels |
| Escape, key left of 1 | Toggle note entry, toggle row step between zero and the previous step |
| F1–F5 | Select octave pairs 12 through 56 |
| F6–F10 | Go to the start, quarter, middle, three quarters or final row of the block |
| Shift-Up/Down, Alt-Up/Down | Previous/next block, first/last block |
| Alt-Left/Right, Ctrl-Left/Right | Move by track or screen |
| Shift-Left/Right, Shift-Alt-Left/Right | Previous/next instrument, jump back/forward 16 instruments |
| Alt with keypad 7/8/2/1 | First, previous, next or last instrument |
| Del, Shift-Del | Clear the note and instrument or erase the entire cell, including all effects |
| Backspace, Shift-Backspace | Shift the current track up or down one row from the cursor. The cursor stays in place |
| Alt-Backspace, Shift-Alt-Backspace | Delete or insert a track at the cursor |
| Tab | Toggle the current row mark in either pattern layout. The standard grid inverts the row number. MED files preserve these marks |
| Amiga-I | Focus the current name on INSTR or in the standard instrument editor |
| Shift-Amiga-I | Clear the name immediately and focus it for typing. The sample and loop settings stay intact |
| Amiga-R | Focus loop start (REP) while INSTR or the standard instrument fields are open. Shift-Amiga-R does the same |
| Amiga-F, Shift-Amiga-F | Toggle the filter or write its current state to the pattern |
| Amiga-X/C/V, add Shift for a block | Cut, copy or paste a track or block |
| Amiga-T, Shift-Amiga-T | Create a tone slide or pitch slide in edit mode |
| Shift-Amiga-O | Create a volume slide in edit mode. Native MUI also accepts Amiga-O. Desktop Ctrl-O or Command-O still opens files |

Ctrl-F1 opens **FILES** in either layout with OctaMED shortcuts. In the
standard layout use **Pattern → Files**, or **Song → Patn. → Files** at
320×240. Pick MED, XM, TMM or MOD before **Save song**. **MED info**
controls whether MED exports include song information. **Save XI** writes
the current instrument. Choose WAV or IFF before **Save sample**. The two
format choices are independent and last until you quit. **Message** opens
the MIDI message editor in builds with synth support.

Choose **Pattern → Files → SMPED** to process the selected sample in
the standard layout. At 320×240 use **Song → Patn. → Files → SMPED**.
The dialog uses the same range and effect commands as the OctaMED sample
page. **Start** and **End** count from zero and include both endpoints.
For example, Start 4 and End 19 select 16 samples. **All** selects the
visible part of the sample. Press Return to apply numeric fields or click a command
directly. The dialog checks the values before editing audio.

* Enter **Size** in sample points (2–131,072), then press Return or
  **Resize**. An empty slot gets a silent sample. For an existing sample,
  choose **Retain** (R), **Clear** (C) or **Cancel** (Esc). Retain preserves
  the beginning of the sample and pads any extra space with silence.
  Shortening the sample clears the loop. Clear replaces all audio with
  silence. Undo restores the previous sample and loop.
* **Wave** switches the bottom of the dialog between effects and a
  288×64 waveform. Drag in either direction to select a range. **Range**
  fills the view with that selection. **+** and **−** zoom around the
  centre. **Full** restores the whole sample.
* **Dots** switches between points and a connected trace. **Draw** edits
  the waveform directly. If necessary it zooms to 288 sample points so
  each point has a column. Each drag is one undo step. Switching back to
  the effects turns off drawing.
* **Play** auditions the selection at the current **Pitch** period.
  **Hear** auditions the visible part of the waveform.
* **Pitch** and **Dest** accept periods from 113 to 999. To choose a
  note, click the note button beside either number and press a tracker
  piano key. **F1** selects octaves 1–2 and **F2** selects 2–3 while
  picking. The pattern editor keeps its own octave. **Esc** cancels the
  pick. A period between notes displays **---**.
* **Rate** converts the whole sample using **Dest** divided by **Pitch**.
  For example, picking C-1 for Pitch and C-2 for Dest halves the length.
  **Undo** restores the original sample.
* **Monitor** stops playback and shows the input on the waveform without
  sending it to the speakers. Either mouse button stops monitoring.
* **Record** arms the input at the rate set by **Pitch**. First set
  **Size** if the slot is empty. Left-click to start recording from
  point zero. Right-click before starting to cancel, or while recording
  to keep the take and leave the remaining audio untouched. Filling the
  buffer ends recording automatically. **Esc** discards the take.
  **Undo** restores the previous sample and selection.
* **Set loop** uses the selection. **Get loop** restores the loop as a
  selection. Pick **Start** or **End** beside **Loop**, then move that
  point by two samples with **<** or **>**, or find a zero crossing with
  **<0** or **0>**.
* **Apply gain** uses the two percentages for a fade or a constant gain.
  **Filt** and **Boost** use depth and phase. **Echo** uses delay in
  samples, **Dec** for the gain decrement and **N** for the repeat count.

* **R>SY** copies up to 128 points into the same work wave as the OctaMED
  sample page. Each tab has its own temporary copy. You can change
  instruments or layouts without losing it. Copying leaves the song
  unchanged.

In the synth editor, select **MED work wave** and choose a destination
wave. On a hybrid, wave 0 is the PCM sample. If it is the only wave,
use **MED wave bank → Add last** and apply before choosing wave 1.
Use the page arrows to choose an operation, then press **Apply**.

* **Paste at start** writes at the **Start** offset and stops at the end
  of the destination wave. **Mix** averages the overlapping points.
  **Add** sums them and clips to the 8-bit range.
* **Replace wave** and **Exchange** require equal lengths. Exchange puts
  the previous instrument wave in the work buffer.
* **Copy to work** copies the inclusive **Start** to **End** range from
  the instrument into the buffer. This also updates the right-hand wave
  on the OctaMED SYNTH page.

The standard layout opens the usual file picker for each operation. The
OctaMED layout keeps the browser on the FILES page. Ctrl-O and the regular
Save buttons keep their existing behaviour.

Ctrl-F2 opens **PLAY** in either layout with OctaMED shortcuts. In the
standard layout choose **Pattern → Play**, or **Song → Patn. → Play**
at 320×240. The dialog shows the units for the current song.

- **SPD** shows the MED speed number. Length shows ticks per line in hex
  in this mode. **BPM** on a MED song uses lines per beat.
  Switching modes keeps the tempo word and remembers the beat grouping.
- The regular tracker toolbar still shows the effective replayer tempo.
  The dialog follows tempo changes during playback. When a MIDI or Link
  input supplies the tempo, the rate and mode controls are disabled.
- Stop playback to change **CH.MODE** or **HQ**. The channel buttons
  set the sound mode independently of the block width. HQ is a session
  setting for the split Paula mixer.
- **Play song** and **Play block** start at the beginning. Hold Shift
  to record. **Cont. song** and **Cont. block** start at the cursor.
  Transport and filter buttons return to the editor.

Ctrl-F3 opens **INSTR** or the standard instrument fields. Ctrl-F6
opens **MISC** in either layout. Use **Config** for application settings.

Ctrl-F4 opens **BLOCK** in either layout. In the standard layout you can
also click **Pattern** or **Patn.** with any shortcut scheme. On the
320×240 editor, select **Song** first.

The standard BLOCK dialog closes after one command. It shares the track
and block clipboard with the classic panel and keyboard shortcuts.
Use **Set** or Return to apply **Lines** (1–256) or **Scale** (2–99).
**Expand** and **Shrink** use the scale you typed. Shrink requires a
factor that divides the row count evenly. **Marks** toggles rows at the
chosen interval, and **0** clears the marks. **Append** and **Insert**
use the current block dimensions. **App. DF** and **Ins. DF** use 64 rows
and four or eight tracks according to the song's channel mode.

Ctrl-F5 opens **EDIT** in either layout with OctaMED shortcuts. In the
standard layout choose **Pattern → Edit** or **Song → Patn. → Edit** at
320×240. **All on** and **All off** affect the bank of 16 tracks containing
the cursor. The standard octave buttons use the tracker's 0–7 numbering.
Classic EDIT shows the lower octave of each pair as 1–9.

Choose **Entry** to write notes. **Up** and **Down** set the row direction.
Combine one with **Track <** or **Track >** to change tracks after each
note. Press a selected direction again to turn it off. Type a step from
1 to 16 and press Return. With **Spacing** on, the cursor moves to the
next multiple of that step. With it off, vertical advance moves one row.
In a data column, **Field <** or **Field >** takes precedence. Standard
MUI shows instrument and effect digits. PPUI also has two volume digits.

Use the arrows beside **Key** to choose a numbered slot, or select
**L.Alt** or **R.Alt** for an effect modifier. **Note** copies the cursor
cell, **Range** copies the selection and **Buffer** copies the BLOCK
clipboard. **Clear** empties the selected slot. Use OctaMED shortcuts
to play programmed keys, change the keypad mapping or use **Space=Del**.

Classic panel and sequence shortcuts above remain available. Ctrl-F7 opens
**VOL** in either layout with OctaMED shortcuts. In the standard layout
you can also click **Pattern → Vol**. At 320×240 use **Song → Patn. → Vol**.
The dialog uses the bank of 16 tracks containing the cursor when it opens.
Each button shows the current level. Click one to select that track.
Use the **Track** or **Master** row to change the level by 1 or 10,
or type a value from 1 to 64 and press Return. Changes take effect
during playback. Close the dialog when finished.
Ctrl-F8 opens MIDI sync and Ableton Link in either layout.
Ctrl-F9 opens TRANS and Ctrl-F10 opens RANGE in either layout.

With the classic layout and OctaMED shortcuts, Left and Right step through
the note, instrument, two command digits and two parameter digits. Alt-Left
returns to the note on the current track or, from a note, the previous
track. Alt-Right goes to the next track. Both wrap at the edges.

Stop playback and enable edit mode to type in a field. In the instrument
field, 0–9 and A–V enter 0–31. Shift adds 32. Songs with more than 63
instruments have a separate prefix position for the higher banks.
In the second command digit, Alt plus a hex digit enters 10–1F.
In the note field, Delete preserves the volume and effects. In a data
field it clears the current digit. In the instrument field of a
63-instrument song it clears the instrument. Shift-Delete clears the
entire cell from any field. With **SPACE=DEL** enabled on EDIT, Space
acts like Delete while stopped and still stops playback while playing.
Ctrl-A toggles downward advance.

With OctaMED shortcuts enabled in either layout, stop playback, enable
editing and focus the note field. Press A or Return to enter a hold
(`-|-`) using the selected instrument. To extend a chord, enable CHRD,
play the notes together and
release them. Shift-Return or Shift-A puts holds on just the tracks that
received those notes. Repeat for more rows. This preserves the effects
and volume on each track. Undo reverses the entire row of holds at once.

With OctaMED shortcuts in either layout, hold Ctrl and Shift and press
a number on the main keyboard to store the current cell in slot 0–9.
To write the programmed cell or range in the note field, enable edit
mode, stop playback and press the same digit with Shift or Caps Lock.
Hold left or right Alt while entering a note to apply
the corresponding effects. These programs last for the current session.
Ctrl-Z and Ctrl-Y undo and redo pattern edits. Changes to block numbering
clear pattern undo history.

With Ctrl held or Caps Lock on, the following keypad keys control the
sequence. Stop playback before changing the sequence.

| Keypad key | Sequence command |
| --- | --- |
| 7 / 1 | First / last position |
| 8 / 2 | Previous / next position |
| 4 / 6 | Decrease / increase the block number at this position |
| 5 | Insert the open block and select the new position |
| Ctrl with 0 / decimal | Insert block zero / delete the selected position |

Caps Lock alone leaves keypad 0, decimal, 3 and 9 on the normal keypad map.
The standard layout’s **Insert** button duplicates the selected position.

The normal keypad map uses the 16 keys from the upper left to the lower
right of the main four-by-four pad. MAP2 uses the digit keys. In track mode
decimal mutes the bank and keypad Enter enables it.

With OctaMED shortcuts enabled, open **EDIT → SEL.INSTR → MAP2** in
either PPUI or MUI. Keypad 1–9 select within the current bank. Keypad
Enter arms one character from the main keyboard, 1–9 or A–V. Zero leaves
the selection alone. Decimal swaps 01–0V with 11–1V. Instrument 10 has
no partner, and selecting a missing slot leaves the instrument unchanged.
These labels use OctaMED’s base-32 numbering.

| Keypad key | Instrument command |
| --- | --- |
| Minus / plus | Previous / next instrument |
| Left / right parenthesis, where available | Lower / raise level by one |
| Divide | Select the last populated sample or MIDI slot |
| Multiply | Pick the instrument at or above the cursor on this track |

### Default shortcuts

For step entry in standard mode, press Space or click Record. In classic
mode, use EDIT ON or E in the status strip. With playback stopped, move with the cursor keys and
play the two keyboard rows starting on Z and Q to enter notes with the
selected instrument. Delete clears the note. Ctrl-Z and Ctrl-Y undo and
redo pattern edits. These shortcuts do not provide live recording.

Both MUI modes are in progress. Some menu actions, tabs, editing tools
and keyboard entry still need native implementations. PPUI-only tools
stay unavailable in MUI. Standard MUI estimates peaks from short intervals
of each active sample. In classic mode E1 and E2 respond to note triggers,
including track and main volume. At PAL speed E1 falls one pixel per frame
and E2 falls two. E2 approximates the original copper gradient with eight
dithered pens. E3 plots 48 consecutive sample values per voice. The classic
pattern cache and effect workspace use about 58 KiB on a four-plane screen.
Workbench windows share the desktop palette.

### Display and audio selection

On OS 3.x, use `PLANAR` for 16 colours or `AGA` for 256 colours.
Both select 640×256. Add `SMALL` for 320×240 or `INTERLACED` for 640×480. Select a size in
`SETUP` to save a PPUI display preference. The regular MUI selector also
offers all three sizes. Classic MUI always uses the 640×256 layout.

Use `WINDOWED` or `FULLSCREEN` with the selected frontend.
The planar OCS/ECS/AGA modes always start fullscreen unless you request
a window on this launch with `WINDOWED` or the setup selector. A planar
window uses the Workbench palette. Use Alt and the cursor keys to pan
when the editor is larger than the window. RTG windows require an RTG
desktop. On PPC use `-windowed` or `-fullscreen` with SDL or MUI.
Amiga PPUI defaults to flat controls and honours a saved preference.

Run `MilkyTracker SETUP` to choose a display and audio driver. The following
examples skip the selector and load a module. Supply the actual path to your
module. SDL builds use `RTG` for their compiled display.

```text
Stack 250000
MilkyTracker PLANAR Work:Modules/Fairlight
MilkyTracker PLANAR INTERLACED
MilkyTracker AGA AHI Work:Modules/Fairlight
MilkyTracker MUI HYBRID Work:Modules/Studio.xm
MilkyTracker MUI INTERLACED WINDOWED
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
* `PAULA` selects ResampleHW explicitly. If AHI or the separate HYBRID
  card cannot be opened during startup, the tracker selects this path
  before allocating samples. For up to four voices it uses direct DMA.
  In five-channel mode AUD0 plays a mix of tracks 1 and 5 while tracks
  2–4 still use direct DMA. Each additional voice splits the next output.
  AUD0 reload interrupts clock double-buffered chip RAM at period 227
  or 124 with HQ. Each voice keeps its own volume and sample position.
  Use PLAY to choose the classic 4–8 voice mode while stopped. This
  leaves the pattern columns intact. In split mode SPD 1–10 changes
  the buffer length, with 11–240 equivalent to 10. Each DMA reload
  advances one tracker tick, including after Fxx speed changes. HQ
  doubles the buffer size while changing the period from 227 to 124,
  making those ticks about 9.25% longer as in OctaMED v4. Selecting BPM
  keeps the beat clock independent of split routing, as does automatic
  splitting of XM songs. In four-channel SPD mode MilkyPlay converts the
  PAL timer periods to the nearest supported whole BPM.
* For other module formats the driver follows song width automatically.
  Above eight voices MilkyTracker extends the pairing in banks of four,
  so tracks 1, 5, 9 and 13 share AUD0 in a 16-track XM. This costs
  additional CPU time and reduces headroom per voice. Both speaker
  routing and sample precision follow the four physical Paula outputs.
* AHI sends the whole stereo mix to unit 0. Install ahi.device, the card
  driver and its audio modes, then configure the unit in AHI preferences.
* `HYBRID` fills the direct hardware voices first. Standard Paula plays
  tracks 1–4, then AHI mixes tracks 5 and up. On the Apollo Arne path the
  split is 1–16 and 17 onwards. Select a separate sound card on AHI unit 0
  and save the preferences. Hybrid reserves the configured audio mode
  through AHI's card API. It rejects missing, Paula, Arne and SAGA modes.
  Connect both physical outputs. The card clock paces 480-frame stereo
  mixer blocks at 24 kHz. AHI's player hook only switches prepared blocks.
* Hybrid defaults to 40 ms of DMA delay and 50% hardware level, calibrated
  against Toccata in FS-UAE. Physical cards, driver settings and external
  mixers can differ. `DMADELAY` accepts 0–100 ms in 20 ms steps and
  `DMALEVEL` accepts 0–100 percent. For example, use
  `MilkyTracker MUI HYBRID DMADELAY 20 DMALEVEL 75 Work:Song.xm`.
  The timing target is PAL 50 Hz. NTSC and Apollo hardware need testing.
* With AHI alone, MUI uses linked 40 ms writes. PPUI uses 20 ms writes.
  For diagnostics, configure with `-DMILKY_AUDIO_TRACE=ON` and redirect
  console output. Hybrid reports elapsed time per 50 blocks and the
  cumulative missed block count. AHI alone reports elapsed time per
  25 writes and how often the other write had already finished. DMA mask
  `f` indicates all four legacy Paula channels are enabled.

### CAMD MIDI on AmigaOS 3.x

The 68k frontends open `camd.library` v37 or newer only when you request
MIDI. Use `CAMD` for the two clusters `MilkyTracker.in` and
`MilkyTracker.out`. Connect a sequencer to those clusters or specify
existing cluster names using `MIDIIN` and `MIDIOUT`. You can enable just
one direction. Keep input and output separate to avoid feedback.

```text
MilkyTracker MUI CAMD SYNCIN SYNCOUT CLOCKDIV=2 Work:Modules/Song.med
MilkyTracker OCTAMED MIDIIN=Keys.in MIDIOUT=Rack.out SYNCOUT
MilkyTracker PLANAR MIDIOUT=Rack.out
```

Incoming notes use the selected instrument unless a key mapping selects
another one. You can play chords in either MUI layout with **CHRD** off.
**CHRD** controls how notes enter the pattern. It does not limit how many
keys you can hear.

### Record MIDI into a song or block

1. Shift-click the scopes in the regular layout or the channel switches
   in the OctaMED layout to arm tracks. In the compact layout you can also
   choose **Scopes → Rec** and click each scope. An **R** marks armed
   tracks. An ordinary mute click leaves the recording selection alone.
2. Shift-click **Play Song** (**Play Sng**, **Play** or the play triangle)
   to record from the first row of the first order. Recording follows
   the song through block changes. For a single block, Shift-click
   **Pat**, **>|** or **PLAY BLOCK**. In the compact layout return to
   **Main** for **Pat**.
3. Play the MIDI keyboard. Notes start on the cursor track if armed,
   then rotate through free armed tracks in this block. If all are busy,
   the next note replaces one in rotation. With no armed tracks in the
   block, or multichannel recording disabled, input stays at the cursor.
4. Press **Stop** to end the take. Shift-click a scope or channel switch
   again to disarm that track.

Recording changes the pattern itself. If two orders use the same
pattern, edits appear in both. Clone the pattern first if you want
the second occurrence to differ. Holding a key into another pattern
writes the release in that pattern, even if the row number is the same.

PPUI and native MUI use the playback row and tick for live MIDI input.
Both honour the recording options for key-off, delay and row rounding.
A short tap can store a key-off effect in the same row as the note.
Delay and key-off share the main effect column. The Shift-click controls
are MilkyTracker extensions. Shift-clicking the OctaMED pattern grid
still extends a range.

PPUI and MUI share the preview channel picker. AHI and hybrid mode use
virtual channels, leaving the song tracks alone. In PPUI this requires
virtual channels to be enabled. Direct Paula shares the four hardware
voices with song playback. The split mixer can also use the extra tracks
of a wider song. Direct Arne has sixteen hardware voices. When all preview
voices are held, the next key replaces one in rotation. Releasing the old
key leaves the replacement playing.

Use **MIDI** in the main editor for clock input, output division and
Ableton Link. The available controls follow the build options. In normal
mode the button is above the sample list. In the compact layout use the
instrument page. In the OctaMED layout use the button beside INSTR.
Choose one incoming clock source. Output division 0 disables clock out,
1 sends the regular clock and 2 sends half speed.

Use **INSTR → MIDI** to set the selected instrument's input and output.
Input 0 accepts all channels, 1–16 selects one and 17 disables input.
This input filter belongs to the editor tab. It does not change the MED
file or filter clock messages. Note releases follow the channel that
started each note. MED stores the output channel and preset for the
first 63 instruments.

Set **Out channel** to 1–16 and choose **When routed**. These settings
also appear under **MIDI routing** in the shared synth dialog.

- **MIDI only** sends notes without starting the attached sample or live
  synth. The sound stays in the instrument, even if the output port is
  disconnected. New output assignments default to this setting.
- **Hybrid** sends the same notes to MIDI and plays the local sound.
- **Out channel 0** plays the local sound alone.

The selection applies to keyboard previews and song playback. Earlier
MED files with both PCM and a MIDI channel open as Hybrid. Select MIDI
only and save as MED to keep the sound attached but silent in MilkyTracker.
The writer uses two optional MilkyTracker expansion tags for this choice.
Other readers may ignore them and play the local sound too.

Presets 1 through 128 send
programs 0 through 127. Preset 0 leaves the current program alone.
**Suppress off** defers normal note releases until transport stop.
For a MIDI-only slot, **MIDI volume** sets the default level from 0 to 64.
Sample and synth instruments use their sample level. A MED Cxx on the
note row overrides that level. MED level 32 sends velocity 63 and level
64 sends 127. Zero silences the note.
These settings are stored in MED instrument slots 1 through 63. XM export
does not retain them.

#### MED commands on MIDI instruments

The replayer uses the instrument's MIDI channel. Tracks addressing the
same channel share pitch bend and controller selection. On a hybrid
instrument the sample or synth still receives its own effect. For example,
04xx controls MIDI modulation and also plays MED vibrato on the sample.

| MED command | MIDI output |
|---|---|
| 05xx, then 00xx | Select a controller, then send a value. 0080 sends zero. 0000 sends nothing. |
| 01xx / 02xx | Raise or lower pitch bend by eight times xx per tick. 0100 or 0200 centers it. |
| 03xx / 13xx | Set absolute bend. 80 is minimum, 00 is center and 7F is near maximum. |
| 04xx | Modulation wheel |
| 0Axx | Polyphonic pressure on the sounding note |
| 0Dxx | Channel pressure |
| 0Exx | Pan |
| 17xx | Channel volume |
| 0FFA / 0FFB | Sustain pedal down / up |
| 1Cxx | Set the instrument's playback preset to 01 through 80 hex. 00 disables program changes for that instrument. |
| 10xx | Send message xx from the song's MIDI dump bank when enabled. 1000 selects the first message. |

When entering a command, put the routed instrument on that row or on
an earlier row in the same track and block. The regular one-character
effect column uses W for 0E, J for 13, N for 17, S for 1C and Y for 10.
1Cxx takes effect before a note on the same row. Without a note it sets
the preset for the next note using that instrument, including on another
track. Stop restores the saved preset for subsequent playback, releases
held pedals and centers bends on affected channels.

#### Reset MIDI effects

With OctaMED shortcuts enabled, press **Ctrl-Space** in native MUI,
**Ctrl-Shift-Space** in Linux PPUI or **left Command-Shift-Space** in
macOS PPUI. Both layouts support this command. In PPUI, Ctrl-Space
or left Command-Space still plays the block.

The command centers pitch bend and sets modulation (CC 1) to zero on
**all 16 channels of the selected output**, including channels shared
with other applications. It leaves held notes, sustain and transport
alone. The next note with a preset sends its program again, including
any current 1Cxx override. The command needs an enabled MIDI output.

#### Keyboard and MIDI input maps

Choose **Input map** in the Synth dialog. Open it from **Sample → Synth**
in PPUI (**Ins. → Smp → Synth** at 320×240), **Instr → Synth** in standard
MUI, or Shift-click **SYNTH** in classic MUI. Keyboard mapping works without
CAMD. To use a MIDI keyboard on AmigaOS 3.x, start with `MIDIIN` or `CAMD`.

1. Choose **New** for an identity map or **Load MAP** for an OctaMED
   `MMP0` file. Loaded maps start inactive. Press **Inactive** to activate.
2. Select **Input key** from 0 to 127, or use **Prev** and **Next**.
   MIDI uses the incoming key number. Computer keys follow the current
   pattern octave and the module's MED note offset.
3. Set **Function** to choose an action. The status line names it.
   For example, assign 1 to play the song and 5 to stop it. A function
   key consumes the press without inserting a note. **Note** returns to
   the stored note assignment. **Reset key** restores one identity entry.
4. For a note assignment, set the note and instrument in decimal, then
   enter the MED command and parameter in hexadecimal. The initial note
   is the key number plus one. Unchanged keys use normal tracker input.
   Explicit MED notes use the module's octave offset.
5. Press **Apply** to use the map in the current document. **Cancel**
   discards the draft. **Save MAP** saves the draft separately. Song
   files do not contain the map. **Delete** removes it from the draft
   and leaves the disk file alone. In the OctaMED layout, **Load MAP**
   and **Save MAP** use the MAP column in FILES. **BACK** returns to the
   draft without transferring a file.

**Masks** shows one hexadecimal keep mask per field. A set bit preserves
the existing bit. For example, `F0` on the parameter preserves its upper
digit. Editing a value clears its mask. Use **Values** to return. The
default masks are `00 3F FF FF` for normal note entry with the selected
instrument and untouched effects. A map affects only the main effect
column. Extra command pages and the volume column are left alone.

With editing enabled and playback stopped, **Chord** (20) places successive
notes on separate tracks of the same row. The first release of a note in
that chord advances by the current spacing. Later releases only stop their
own notes. **Reset** on RANGE (**RST** in the classic layout) controls
whether the cursor returns to the starting track.
**Erase** (16) clears the note and instrument. **Hold** (17) clears the
note and sets the selected instrument. Both keep volume and effects.

**Play song** (1) starts at order zero, row zero. **Play block** (2)
starts the current pattern at row zero. **Continue song** (3) and
**Continue block** (4) start at the cursor row, even when stopped.

#### Embedded MIDI messages

Select **MIDI messages** in the Synth dialog. Open it from **Sample → Synth**
in PPUI (**Ins. → Smp → Synth** at 320×240), **Instr → Synth** in standard
MUI, or Shift-click **SYNTH** in classic MUI. Editing works without CAMD.

* **New** appends a message. **Insert** adds one before the selected entry.
  Both start with eight zero bytes. **Clear** zeroes the selected message
  without changing its length or name.
  **Delete** removes the selected entry. Inserting or deleting shifts later
  entries without rewriting pattern commands. Check their numbers afterwards.
* **Msg** counts from 1 to 256. The status line shows the corresponding
  hexadecimal pattern commands. For example, message 2 uses `1001` or `Y01`.
* **Name** holds up to 20 bytes. **Len** sets the decimal length from 1 to
  65536 bytes. Increasing it adds zeroes. Decreasing it removes trailing bytes.
* Enter up to 16 hexadecimal byte pairs per row, with optional spaces.
  Typing overwrites bytes from the start of that row and can extend the
  message. **Prev** and **Next** scroll one row. **Offset** selects a
  zero-based decimal byte position for **Insert 00** and **Delete byte**.
  Use **Len** to remove the final byte.
* **Apply** updates the open song. **Cancel** discards all edits to the bank.
  The editor never transmits data. An invalid stream can be saved for later
  editing and will be skipped during playback.

#### Record MIDI messages

On AmigaOS 3.x, start with an input such as `MIDIIN=Keys.in` or use `CAMD`.
Select a message, set **Len** to the largest take you expect, then press
**Capture**. The counter shows how many bytes have arrived. Send the data
from your device. **Stop** ends a take manually.

* **Auto F7 on** ends the take at the first SysEx terminator and shortens
  the message to the recorded byte count, including when you stop manually.
* **Auto F7 off** lets you record multiple packets. Stopping early replaces
  only the prefix. **Clear** first if you want zeroes in the unused tail.
* Both settings stop when the message is full. CAMD delivers complete
  events with explicit status bytes. Allow room for those bytes even if
  the device uses running status. MIDI clock and other real-time events
  stay out of the recording and continue to follow the sync settings.

An empty take, an input error or a packet that cannot fit leaves the draft
unchanged. Increase **Len** and retry if needed. **Apply** commits the
draft to the song. **Cancel** also stops an active recording. Capturing
does not enable playback of embedded MIDI messages.

#### Standalone OctaMED messages

**Load new** appends one message from an OctaMED `MDU0` file. **Load here**
replaces the selected message's bytes and keeps its name. Both operations
edit the draft until you choose **Apply**. **Save MSG** immediately writes
the selected draft message to disk, even before Apply. Cancelling the editor
doesn't undo that file write. A message file contains the raw MIDI stream.
Names and other message metadata stay in the MED module.

In the OctaMED layout on PPUI and MUI, open **FILES → MSG**. Select a
filename before opening MSG or pick one when you choose a file operation.
Use **LOAD** or **SAVE** next to MSG, or **BACK** to return to the draft
without transferring anything. In the standard layout, MUI uses the
native Amiga file requester and PPUI uses its platform file chooser.
If PPUI finds an existing file, select **Overwrite** to confirm.
Linked MED collections are protected from message and map exports.

**MIDI dumps can change settings on connected devices.** Output starts
disabled whenever you load a song or change its bank. For a trusted song
with a message bank, open **MIDI sync**, set **Send MED dumps** to 1 and choose **Apply**.
This requires a CAMD output. The setting applies only to the open song.

10xx uses the MIDI channels in the message itself, so a sample track can
also trigger it. Messages precede notes on the same tick. The player
accepts complete MIDI messages, including running status and framed SysEx.
It skips the entire entry if it contains an incomplete message or a status
byte inside a SysEx payload. Large SysEx transfers can delay other events
while CAMD waits for the device. MED saves preserve the bank, names and
original message bytes even with dump output off. XM export omits them.

#### Clock settings

Open **MIDI** in either layout. When both sync methods are available,
choose **MIDI clock** under **Sync via**. The Amiga controls use the CAMD
ports opened at launch. Changing the clock source stops playback.

* `SYNCIN` waits for MIDI Start and follows incoming clocks. Stop saves
  the next tracker tick and its timing relative to the MIDI clock.
  Continue waits for the next clock before playing. It skips past notes
  in the saved row and keeps later delayed notes on their original ticks.
  Stop releases sounding notes. Continue does not restore sample tails.
* `SYNCOUT` sends transport and 24 timing clocks per musical beat before
  division. [Beat grouping](#beat-grouping) determines the tracker ticks
  per beat.
  `CLOCKDIV=2` sends every second pulse. Values 1 through 24 enable output
  at the chosen divisor. In the dialog, 0 disables clock output.

For internal playback the tracker schedules each output clock at its
position in the musical beat. A beat can contain more or fewer than
24 tracker ticks. The output task spaces clocks within a tick and within
each audio buffer, including the linked writes used by AHI. Stop cancels
future clocks. Incoming MIDI follows the received pulses.

With Link and MIDI clock output enabled, the tracker schedules MIDI
Start or Continue and the first clock at the Link launch time. Changing
the Link rate changes the pulse spacing before `CLOCKDIV` is applied.
Stopping before launch cancels the queued transport and clocks. With
direct Paula or Arne output the CAMD task sends clocks between hardware
interrupts, while the audio registers keep their usual update rate.

With MIDI output enabled, a priority 5 Exec task sends queued notes,
controllers, transport and clocks independently of screen updates. It
uses timer.device for clock deadlines. The audio interrupt only queues
and signals. AHI stereo starts the unit with one silent PAL frame when
opening it so the first device write finishes before playback begins.
Input and song-owned MIDI dumps stay on the application task. Later events wait for a pending dump to keep
wire order intact. MIDI Clock input accepts Song Position Pointer followed
by Continue. Four pointer units equal one quarter note. The beat grouping
sets the row spacing. With two rows per beat, pointer 1 lands halfway
through the first row. With sixteen rows per beat, it lands on row 4.
A pointer beyond the song stops playback. Start always returns to zero.
In Live 12, use MIDI Clock Type **Song** to send position changes in MIDI clock mode.

### Ableton Link on AmigaOS 3.x

Open **MIDI** in either layout on AmigaOS 3.x, Linux or macOS.
Choose **Sync via → Ableton Link**. Set **Link direction** to **Off**,
**In** or **Out**, then **Apply**. Selecting Link here turns off MIDI clock
input and output. MIDI instrument ports remain available. On AmigaOS 3.x
you can also configure a Link-to-MIDI clock bridge at launch as shown below.

| Mode | Tempo source | 1/2 at 120 BPM | 2x at 120 BPM |
| --- | --- | --- | --- |
| In | The Link session drives the tracker | Play at 60 | Play at 240 |
| Out | The current song drives Link | Send 60 | Send 240 |

**Link start/stop** follows the selected direction. Changing direction stops
playback. The ratio can change during playback. While following, the main
BPM display shows the effective rate. The upper panel also shows the song
and session tempos, abbreviated **S** and **L** in the standard layout.
The MIDI page shows both with two decimal places. Changing the Link rate
does not overwrite the module tempo.

#### Link launch and loop

With **In** and **Link start/stop** on, set **Launch grid** to match
[Live 12's global launch quantization](https://www.ableton.com/en/live-manual/12/synchronizing-with-link-tempo-follower-and-midi/).
The default of **4 beats** matches one bar in 4/4. Both apps can wait up
to one bar for the same boundary. Stop cancels a pending start.

Live 12's Link transport does not send its Arrangement loop points.
On the same Mac the optional [Live 12 Remote Script](../INSTALL.md#follow-the-live-12-arrangement-loop-on-the-same-mac)
reads the Arrangement start marker for the next launch. Moving the brace
or disabling looping updates the running player. The script does not
follow Session clip loops or continuous playhead scrubbing.

Without the script, set the range locally, counting session beats from
zero. Choose **Apply**, then stop and start from Live. The range takes
effect on that start. It leaves ordinary Play Song and the file unchanged.

| Live range in 4/4 | From beat | Loop beats |
| --- | ---: | ---: |
| Full song | 0 | 0 |
| 1.1.1 to 4.1.1 | 0 | 12 |
| 1.1.1 to 5.1.1 | 0 | 16 |

The tempo multiplier changes how many tracker rows fit each session beat.
The range must fall on whole rows and fit in the song. It counts rows
in play order. Pattern jumps and delays can change which notes fall inside
the range. Loading a new song clears the range.

#### Beat grouping

A MIDI quarter note has 24 clocks. A tracker beat has **rows per beat ×
ticks per row** ticks. For XM and MOD the musical BPM equals the timer BPM
multiplied by 24 and divided by that tick count. For example, 125 with
six ticks per row at four rows per beat means 125 BPM. Three ticks per
row at that grouping means 250 BPM.

**Rows/beat** sets the grouping for both MIDI clock and Link. Zero uses
four rows for XM and MOD and the stored beat length for MED in BPM mode.
Four-channel classic MED also uses the PAL CIA timer period, including
speeds beyond the editor's 624 limit. In SPD mode the saved BPM grouping
can be inactive. When the first block has at least four equally spaced
onsets covering the entire block, automatic grouping uses that interval.
Otherwise it uses the saved grouping or four rows. A repeating subdivision
can be faster than the intended beat. Set the grouping explicitly in that
case. It is a playback setting for the current player.

For example, four notes on rows 0, 16, 32 and 48 of a 64-row block
give 16 rows per beat. With four ticks per row that means 64 tracker ticks
for every 24 MIDI clocks. At PAL SPD 200 this is about 282.88 BPM. Use
32 rows per beat for about 141.44 BPM if each beat contains two notes.

#### Amiga command line

```text
MilkyTracker PLANAR LINK Work:Modules/Song.med
MilkyTracker MUI LINKSTART MIDIOUT=Rack.out SYNCOUT CLOCKDIV=2
MilkyTracker OCTAMED LINKSTART Work:Modules/Song.med
MilkyTracker MUI LINKSTART LINKSEND Work:Modules/Song.med
MilkyTracker MUI LINKCREATE=135 LINKSTART LINKSEND Work:Modules/Song.med
```

With `LINK`, press Play to start on a beat once the clock has locked.
`LINKSTART` enables Link and follows remote start and stop. A remote
start plays the song from the beginning. CAMD can forward the clock,
including at half rate with `CLOCKDIV=2`. Turn off `SYNCIN` before selecting
Link. MIDI note input can stay on. `LINKCREATE=135` starts a session at
135 BPM. Other Link applications can join later.
If two sessions meet, the older clock wins. Within half a second, the
lower session ID wins. When the last peer leaves, MilkyTracker keeps
playing at the current tempo and beat position. Select **In** to follow an external clock.

`LINKSEND` enables Link and publishes local transport commands to the
connected peer. Enable Start Stop Sync there too. After the clock locks,
Play and Continue schedule the local and remote starts on the next beat.
Stop during playback takes effect immediately and can cancel a scheduled
start. Link shares the playing state. Each application chooses its own
song position. Row previews, file operations and tab switches stay local.
Incoming commands do not trigger another outgoing command. Commands
issued before lock are never sent to a later peer.

In **Out** mode, changing the song tempo or switching documents can
publish a tempo change. Keep the scaled session tempo in the range of
20 to 999 BPM. **In** mode follows the network clock without publishing
song tempo changes.

The foreground song uses IPv4
[Link v1 discovery and clock measurement](https://github.com/Ableton/link/tree/5ba907ae027a8c2ec8824463e37296dcefc5e9be/include/ableton)
and needs `bsdsocket.library` v4 or newer with multicast on the default
interface. Session creation announces the clock on the network and tracks
up to eight peers. The default follower mode selects one peer and locks
after three clock measurements. In follower mode, playback stops if the
peer leaves, its announcement expires or measurements stop for two seconds.
On Amiga, the application supplies up to 125 ms of upcoming tick deadlines.
Desktop audio can follow the last measured tempo for up to two seconds
while the display stalls, bounded by the lifetime of the measurement and
peer announcement. Tempo edits and new transport commands take effect
when polling resumes. Audio checks the clock between polls,
respects scheduled stops and accounts for ticks already played when the
next measurement arrives. AHI uses the sample count to space consecutive
buffers rendered in one pass. Stalls beyond the projection window or
late measurements can still cause clocks to arrive together.

For FS-UAE builds that cannot join multicast, set
`bsdsocket_library = 1` in the emulator configuration. Run
`python3 platforms/amiga/forward-link.py` on the host and use
`LINKPORT=28108` in the Amiga command line. This enables Link on a
loopback-only port. Add `LINKSTART` for transport input or `LINKSEND`
for output. To create a session, start the helper with `--create` and
use `LINKPORT=28108 LINKCREATE=135` in the guest. The helper uses the
next port (28109 by default) for guest announcements. It confines
multicast to the host's loopback interface. The guest exchanges clock
measurements directly with local Link applications.

### Jenkins builds

Jenkins runs the entries in `JenkinsEnv.json` in parallel. Each job uses
`amigadev/crosstools:<DockerTag>` and gets its own build directory, stash
and LHA archive. Both 68k jobs use newlib. GCC 16.2.1 in the 68k image
rejects `-m68080`. The builds retain runtime Apollo detection.
The Linux package requires a worker labelled `linux && amd64 && docker`
because its image has no ARM64 manifest. The four Amiga jobs can run on
either architecture.

| Target | Docker tag | Configuration |
| --- | --- | --- |
| AmigaOS 3.x | m68k-amigaos | 68000 GadTools, 68020 soft-float or 68040 hard-float native |
| AmigaOS 4.x | ppc-amigaos | PPC newlib, SDL2 |
| MorphOS | ppc-morphos | PPC, SDL2 |
| Linux | x86_64-linux | SDL2 |

All four Amiga jobs include both MUI layouts. To reproduce a job, run
`platforms/jenkins-build.sh` inside its image from the checkout root.
Pass the Docker tag, a fresh output directory and that row's BuildParam
arguments. For example, inside `amigadev/crosstools:ppc-morphos` run

```sh
platforms/jenkins-build.sh ppc-morphos build/ppc-morphos -DAMIGA_FETCH_PPC_SDK=ON
```

The shared AmigaPorts `cmake/CPM-init.cmake` loads CMakeAmigaCommon and
the license helper on all three Amiga operating systems. The root
`CMakeLists.txt` selects project dependencies from `package-lock.cmake`.
The first configure needs network access or a populated CPM cache.
For a read-only checkout, mount a writable cache at `external/` inside
the source tree. Build the `write-licenses` target for `third_party.txt`.

Jenkins enables `AMIGA_BUILD_ZLIB` to compile zlib with each target's
C runtime. The 68k newlib build omits the optional nonblocking and
close-on-exec gzip modes because this runtime lacks `fcntl`.

### Build the 68k executables

`AMIGA_CAMD` defaults to ON. It needs CMake 3.19 or later, Git, the SDK
MIDI headers and the host `sfdc` tool. CMakeAmigaCommon generates the CAMD
client headers from `src/tracker/amiga/sfd/camd.sfd` in the build tree.
Use `-DAMIGA_CAMD=OFF` to skip CAMD and header generation.

`AMIGA_LINK` defaults to ON for 68k builds and works independently of
CAMD. Use `-DAMIGA_LINK=OFF` to omit the receiver. Networking stays off
at runtime until you enable Link.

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
build_amiga68k build-000 GADTOOLS -DM68K_CPU=68000 -DM68K_FPU=soft -DM68K_CRT=nix20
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
emulator playback on PPC remain untested. Set `AMIGA_FETCH_PPC_SDK=ON`
to fetch the OS4 MUI SDK or MorphOS SDL2 SDK via CPM as Jenkins does.
The manual SDK example below uses an external
[SDL 2.32.11 MorphOS SDK](https://morphos-storage.net/?id=2468135)
mounted read-only. Point MOS_SDK at its SDK directory. The manual
examples disable zlib because of a C runtime mismatch in the OS4 SDK.
The OS4 example uses headers from the
[official MUI SDK release](https://github.com/amiga-mui/muidev/releases/tag/MUI-5.0-20210831).
The MorphOS compiler image includes MUI headers.

```bash
build_amiga_ppc() {
  local target=$1 dir=$2
  shift 2
  mkdir -p "$dir" external
  docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/src:ro" \
    -v "$PWD/external:/src/external" -v "$PWD/$dir:/build" -w /build "${mount_sdk[@]}" --entrypoint sh \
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

The importer recognizes MMD0, MMD1, MMD2, MMD3 and MMDC. It reads
big-endian fields explicitly, checks file-relative offsets and works with
variable-size blocks, sections, play sequences, command pages, tempo modes,
track volumes and stereo positions. Signed 8- and 16-bit PCM, delta data,
loops, IFFOCT mappings and planar stereo are handled. Stereo samples are
mixed down to mono for the editor.

When you open a linked multi-song MED, choose a song by number and
title in **Import one MED song**. Both native MUI layouts and PPUI
offer the same choices. The editor loads that song's blocks, order,
tempo and mix settings with the collection's shared instruments and
annotation. The editor adds a suffix such as `-song-2` to the suggested
filename. Use a new filename for each collection export. The editor
protects existing linked MED files from replacement.

Choose MED as the output format. **Current** writes the song you are
editing. **All** puts it back in its original position alongside the
other songs. Instrument edits affect every song because they share
one sample table. **Cancel** leaves the destination untouched. To edit
another song, open the newly saved collection and select that song.
Separate editor tabs do not merge changes.

The editor keeps the other songs' pattern and sequence data in memory
without duplicating the samples. It writes these records directly,
preserving their original commands and adjusting file offsets. MMD0
patterns expand to MMD1. MMD1, MMD2 and MMD3 collections retain their
format. In classic MUI, leave **INFO** enabled to keep song titles,
instrument names, annotations and colours.

For WAV export, `milkycli` defaults to the first song. Numbering starts
at 1, just as in the chooser.

```sh
milkycli collection.med -med-song 2 -output second.wav
```

MED Packer files (`.mmdc`) use compressed MMD0 patterns. The loader
decodes one cell at a time without allocating an unpacked pattern copy.
Keep the original file if you need the packed version. Saving as MED
writes a regular MMD1 or MMD3 module.

Use the disk menu's `.med` option to export PCM, synth and hybrid instruments.
The exporter writes MMD1 for classic songs with up to 16 columns
per block. It uses MMD3 for wider samples, additional tracks, lower notes
and multiple effects. A split-mode SPD tempo must fit one of the ten
DMA rates. Four-channel SPD needs MMD1 output.

The editor opens MED directly in PPUI and both MUI layouts. It keeps
the decoded notes, block widths, line marks, unused blocks, split mode,
RGB4 colours and live synth programs in memory. It maps samples into
16 editor slots per instrument without copying the audio. SoundStudio
blocks retain up to four command columns, including gaps between pages.
Whole-cell edits move those columns together. When pasting into a
narrower block, only columns that fit the destination are copied.

The standard desktop editor still defaults to XM when opening MED. Choose MED to keep
the additional commands and export to a new file. XM can lose effects,
note range and precision. XM export rejects MED blocks longer than 256
rows if they would be included in the output.
Export rejects some unsupported features before opening the destination,
including arbitrary XM envelopes, multiple mapped samples, nonzero restart
positions and unencodable effects.

For PCM instruments, the editor translates MED Hold and Decay to a volume
envelope and keeps the original rates. MED export checks that the active
curve still matches those rates. Editing the curve independently can make
the song unsuitable for MED export. Live MED synth and hybrid instruments
store the rates in the synth program.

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

The synth editor has separate modes for MilkySynth and the MED player.
MilkySynth generates a PCM sample on Apply. MED mode edits live volume
and waveform tables in pages of six hexadecimal bytes, plus length, speed,
hold and decay. Use the first mapped sample as wave zero.

The same instrument synth dialog is available from the PPUI sample
editor's Synth command and **Instr → Synth** in standard MUI. Select a
tool group using the PPUI arrows or MUI selector. **Prev** and **Next**
choose the operation named above the parameters. **Apply** runs the
selected operation. Apply table edits before starting a wave operation.

| Group | Operations |
| --- | --- |
| MED instrument type | Choose live synth or hybrid. The hybrid keeps PCM as wave zero. |
| MED table tools | Insert or delete a volume or waveform byte, or generate a transition at a hexadecimal table address. |
| MED wave bank | Resize, insert, append, delete the selected or last wave, interpolate between endpoints, or reset the bank and tables. Reset requires a second Apply. |
| MED wave tools | Scale volume, stretch, draw a line, reverse, double, clear, rotate, copy, mix or add from another wave. |
| MED wave shapes | Generate a sine, falling or rising ramp, triangle, square, noise or silence. |

These commands use zero-based wave numbers and inclusive range endpoints.
In MUI, press Return after typing a wave number to refresh its parameters.
A new MED program needs an existing sample. Choose its type and apply
before editing its waves.

#### MED command tables

In the standard PPUI and native MUI layouts, open **Pattern → Synth**.
At 320×240 use **Song → Patn. → Synth**. With OctaMED shortcuts,
Ctrl-F4 opens the same Pattern menu. Select a live MED instrument and
turn on **Edit** in the dialog. This switch is independent of pattern
recording. **Program** opens the combined editor in synth-enabled builds.

In either classic layout, click **SYNTH** to edit the live program in
place. For a sample instrument, the left pane offers the shared editor
and the SYNTH and HYBRID conversion commands. Shift-click **SYNTH** to
open the shared editor directly. Click **====** to return to the pattern.

* The six-row table shows decimal and hexadecimal addresses, volume
  commands and waveform commands. Select a row by clicking its entry.
  Up and Down move between rows. Left and Right cycle through **Cmd**,
  **High** and **Low** in VOL, then the same fields in WF. The standard
  dialog also lets you click a field and use the keypad below it.
* Enable **E** in the classic layout or **Edit** in the standard dialog.
  In **Cmd**, press 0 to clear the byte for numeric entry. Enter 00–7F
  as two hex digits. The second digit advances to the next row. A command
  key writes the opcode and selects the high digit on the next row.
  Edits take effect immediately.
* INS (Return) and DEL move bytes and adjust jump targets. The table
  holds at most 128 bytes. Insert before the protected final byte.
  G.TRN inserts intermediate waveform numbers between the current
  entry and the preceding one when there is space. Select the VOL or WF
  speed field and use its arrows to adjust the initial rate from 1 to F.

| Cmd keys | VOL | WF |
|---|---|---|
| S, W, D, U | SPD, WAI, CHD, CHU | SPD, WAI, CHD, CHU |
| H, J, Shift-J | HLT, JMP, JWS | HLT, JMP, JVS |
| E | EN1 | ARE |
| Shift-E, Shift-S | EN2, EST | |
| V, Shift-V, R | | VBD, VBS, RES |
| Shift-W, A | | VWF, ARP |

#### Waveforms

In standard PPUI and native MUI, open **Pattern → Synth → Wave**.
At 320×240, start with **Song → Patn.** instead of **Pattern**.
**Live** edits the selected instrument wave. **Work** edits the temporary
buffer shared with SMPED in the current song tab. The graph shows one
side at a time, with two pixels per sample. **Tables** returns to the
command editor.

Use **Bank** to select a wave by number, change its length or insert,
append and delete waves. Enter a number and press Return or **Set**.
For a hybrid instrument with only a PCM sample, choose **Append** to
create a live wave, then **Wave** to draw it. Use **Live>Work** to take
a copy and **Work>Live** to write it back. The two waves must have the
same length to copy back or swap.

To interpolate waves, use **Mark start**, select a wave at least two
positions away and press **Transform**. The volume and stretch fields
apply to the side and range selected on the Wave page. **Reset waves
and tables** asks for confirmation and is disabled for hybrids.

In the classic layout the same commands surround two side-by-side panes.

* WF selects an existing wave by decimal number. The left pane edits its
  signed 8-bit samples. The right pane is a temporary work buffer. COPY
  transfers a wave in the indicated direction. Copying back and exchanging
  waves require equal lengths. MIX averages the two signals and ADD clips
  their sum. UNDO swaps the last edited wave with its previous contents.
* PIXEL sets a point. LINE connects successive clicks. Use the range
  endpoints for clearing, doubling, reversing or rotating a region.
  Range COPY and CUT transfer the left selection to the work buffer.
  CUT silences the selected region and PASTE starts at the range start.
  The shape buttons generate a whole cycle in the selected pane.

* **LEN** accepts 2 to 128 bytes. Odd lengths round down to whole words.
  The minus and plus buttons change length by two bytes. Shortening a
  wave retains the tail for later expansion during editing. Only the
  active length goes into the file.
* **ADD HERE** inserts a silent wave at the current number. **ADD LAST**
  appends one. Both select the new wave. **DEL HERE** removes the current
  wave and **DEL LAST** removes the final one. A bank holds 1 to 64 waves.
  Wave numbers shift with insertion and deletion. Check table references
  afterwards because the command bytes stay unchanged.
* The **<**, **+** and **>** buttons place both range endpoints at the
  beginning, midpoint or end. Enter a signed point offset in **STRETCH**
  and press Return to move the start point and resample both sides of
  the split. **VOL.CHG.** takes a signed percentage of the current level
  inside the inclusive range. Use 50 to halve it or -100 to invert it.
* For **TRANSFORM**, choose one waveform, click **START**, choose the
  other and click **DO!!**. This interpolates the intervening waves
  without changing either endpoint. **ALL** beside CLR asks before
  replacing the bank with one silent 128-byte wave and default tables.

Changes to bank structure, length and multi-wave transforms stop playback
before updating audio buffers. Wave UNDO covers individual signal edits.
Hybrid wave zero is PCM and stays protected. Edit it in the sample editor.
Adding a wave from hybrid zero with ADD LAST creates a 128-byte wave.

Save to MED to keep the live programs. Export to XM renders one C-4 at
the initial tempo into a 16-bit sample, up to eight seconds long. The
exporter looks for a repeating program state to set a loop. XM playback
transposes the entire recording, so changes of pitch also change modulation
speed. The original document retains its live tables and waveforms.
Reopening the XM restores PCM only. Replacing the underlying sample buffer
detaches the program. MED export rejects incompatible edits to the preview
envelope or vibrato.

The following limitations still apply.

* MilkyPlay accepts up to 64 tracks from MED. The editor limits songs
  to 32 channels. The order and pattern tables each hold 256 entries.
* Hold extensions, unusual table commands,
  timing and pitch can still differ from the original player. The active
  song uses a flattened play sequence. Command pages beyond the fourth
  column are ignored. The editor has no dedicated command page selector.
* **All** requires readable song records in one format. If the editor
  cannot preserve a linked song, it offers only **Current** and **Cancel**.
  If a classic song edit needs SoundStudio features such as 16-bit samples,
  export **Current** separately. The editor cannot upgrade an entire
  classic collection to SoundStudio.
* The loader does not implement SoundStudio echo or all extended
  effects. MED export cannot reconstruct stereo sample pairs.

### Sources and verification

The implementation draws on Teijo Kinnunen's 1992 FileFormat.doc and
Commands supplied with OctaMED Professional 4, the later
[MMD format specification](https://github.com/dv1/ion_player/blob/master/extern/uade-2.13/amigasrc/players/med/MMD_FileFormat.doc),
and the OpenMPT [MED loader](https://github.com/OpenMPT/openmpt/blob/84ca94216d4bca48b8a59fc856c8e63681cb17ea/soundlib/Load_med.cpp)
and [synth player](https://github.com/OpenMPT/openmpt/blob/84ca94216d4bca48b8a59fc856c8e63681cb17ea/soundlib/InstrumentSynth.cpp).
See [OpenMPT-LICENSE.txt](OpenMPT-LICENSE.txt) for attribution and redistribution terms.

A two-song MMD1 saved in OctaMED Professional 4 was edited in MilkyTracker
under FS-UAE. After saving **All** and reopening and saving both songs
in the original program, the output differed from the initial file in
exactly the edited byte, the second song's ticks per row.

For MED Packer, the additional references are the
[libxmp MMDC reader](https://github.com/libxmp/libxmp/blob/5c63c2f7809dc6f17342df738a3dde5ca65221c9/src/loaders/mmd1_load.c#L427-L452)
and its [TTUNE regression test](https://github.com/libxmp/libxmp/blob/5c63c2f7809dc6f17342df738a3dde5ca65221c9/test-dev/test_loader_mmdc.c).
The compressed song, an unpacked MMD0 equivalent and the MMD1 saved
in the Amiga editor rendered identical PCM at 22,050 Hz in MilkyPlay.

On a host with MilkyTracker's normal build dependencies, run the regression
suite from a separate build directory.

```bash
cmake -S . -B build-tests -DMILKYPLAY_TESTS=ON
cmake --build build-tests --target milkyplay_tests
ctest --test-dir build-tests --output-on-failure
```

For a native layout regression check, open PLAY in fullscreen classic MUI.
Dump the four 640×256 screen bitplanes in order from plane 0 to plane 3,
80 bytes per row, most significant bit first, without a header or palette.
With DEP2 enabled, dump just planes 0 and 1.
Run `python3 tests/ClassicPanel.py PLAY.planes` to check the bevels, margins,
timer frame and both slider tracks. For a dump taken on the FILES page, run
`python3 tests/ClassicPanel.py --files FILES.planes` to check the toolbar,
path fields, lists and scrollbar frames. For SLIST below PLAY, use
`python3 tests/ClassicPanel.py --slist SLIST.planes` to check both lists,
the status line, command bank and scrollbars. Use
`python3 tests/ClassicPanel.py --notation SCORE.planes` with the notation
panel below PLAY for the staff, duration selectors and preset frames.
Use `--synth` for the two waveform panes, command columns and button bank.
For a four-colour 640×256 Workbench capture, leave the window at its
initial position, scroll fully right and use `--window-score` to check
both staves and the visible controls during playback.
Use `python3 tests/ClassicPanel.py
--instr INSTR.planes` to check the instrument fields, frames and volume
slider. Use `python3 tests/ClassicPanel.py --block BLOCK.planes` to check the
BLOCK controls, margins, number fields and single and double length arrows.
Use `python3 tests/ClassicPanel.py --edit EDIT.planes` to check the EDIT
frames, margins and proportional label spacing. Use
`python3 tests/ClassicPanel.py --misc MISC.planes` to check the MISC
palette, button frames and all three RGB slider tracks. Run
`python3 tests/ClassicPanel.py --volume VOL.planes` on tracks 0–15 for
the volume selectors, arrows and caption spacing. Use
`python3 tests/ClassicPanel.py --trans TRANS.planes` to check the TRANS
controls, annotation frame and playback slider. Use
`python3 tests/ClassicPanel.py --range RANGE.planes` to check the track
switches, nested RST control, echo fields and selection bounds.
The checks assume the
default MUI theme and are independent of song position and host scaling.

The test executable also accepts a source module and an unused output path for a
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

The optional `--editor` step prepares the same 32-channel pattern storage
and sample slots as the tracker. Fairlight, Fugue and Jarre-Like.MED produced byte-identical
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
lines per beat. Effective playback tempos are capped at 624 BPM.
Classic SPD and MED BPM songs retain F01–FF0 operands in the editor
and on MED export. The player interprets them using the current tempo
mode. XM export limits pattern tempos to 32–255 BPM.

OctaMED 4’s Commands guide says FFE stops the song. In Jarre-Like.MED,
block 12, row 50 contains FFE. MilkyPlay stops there at 152.46 seconds.
Removing only FFE in a temporary copy gave 154.55 seconds. The installed
libopenmpt reported 154.88 seconds for the original. The other eight
renders were within 0.8 seconds of libopenmpt’s reported durations.

FS-UAE checks used Kickstart 3.1, PAL and accelerated CPUs with extra fast
RAM. The 68020 soft-float build ran on OCS and ECS. The 68040 build ran
on AGA, Picasso96 uaegfx, SDL 1.2 and SDL2. MUI 3.8
checks covered the selector, native standard ASL load, WAV save and reload,
playback, note entry and undo in both layouts, horizontal channel scrolling,
the classic FILES page, Fairlight transport and Fugue synth editing.
The latter included saving a live MED program and exporting PCM to XM.
The 16-track OSS.r-type test with emulated Toccata showed completed nonzero
AHI writes with no I/O errors and all four Paula DMA channels enabled.
These checks do not measure analog output, long-term synchronization,
stock machine performance or every MUI action. No ROMs, modules, system
libraries or third-party executables are distributed here.
