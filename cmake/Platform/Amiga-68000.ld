/* The stock libstdc++ archive carries unaligned DWARF frame pointers even
   when the application is built without exceptions. LoadSeg relocates each
   one with a longword access, which traps on 68000. Omit those records and
   their registration list for this no-unwind executable. */
SECTIONS
{
  /DISCARD/ : { *(.eh_frame .list___EH_FRAME_BEGINS__ .dlist___EH_FRAME_OBJECTS__) }
}
INSERT BEFORE .text;
