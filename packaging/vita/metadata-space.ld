/* vita-elf-create appends SCE metadata to the first load segment. */
SECTIONS
{
    . = ALIGN(0x1000) + 0x2000;
}
INSERT BEFORE .init_array;
