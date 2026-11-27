/* Vita: vita-elf-create appends the module info (about 4 KB) after the code segment, and the
   linker starts the data segment at the next 64 KB boundary. A merge once left 716 bytes
   between them ("segment 1 overlaps"). The code segment now always ends just past a 64 KB
   boundary (at most 64 KB of padding), so the data starts a full block later. Augments the
   default linker script. */
SECTIONS
{
  .vita_gap (READONLY) :
  {
    . = ALIGN(0x10000);
    BYTE(0)  /* real contents: padding in the file, not zero-fill memory */
    . = ALIGN(0x10);
  }
}
INSERT AFTER .eh_frame;
