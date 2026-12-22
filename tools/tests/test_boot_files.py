# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the patched bootloader's menu and file reads against host files and
disk images."""

import platform
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Stand-ins for the Rockbox headers cfw-file-ipod6g.c includes. Staging goes to
# a host buffer, FAT files are host files below the working directory, and the
# disk is an image file read through storage_read_sectors. The menu's input is a
# string of keys and its screen the text it draws.
SHIM = r"""
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <setjmp.h>
#include <assert.h>
#define CFW_STAGE_START 0u
#define CFW_COMPANION_START 0xc00000u
#define CFW_STAGE_END 0x1000000u
#define CFW_BOOTSTRAP_BYTES 0x1f800u
#define CACHEALIGN_ATTR
#define BOOTDIR "/.rockbox"
#define BOOTFILE "rockbox.ipod"
#define HZ 100
#define IF_MD(...)
#define MIN(a, b) ((a) < (b) ? (a) : (b))
static unsigned char staging[CFW_STAGE_END], iram[CFW_BOOTSTRAP_BYTES];
#define S5L8702_UNCACHED_ADDR(p) (staging + (uintptr_t)(p))
#define IRAM0_ORIG iram
static jmp_buf stopped;
static const char *error;
static int handed_off, powered_off, loading;
static long current_tick;
#define TIME_AFTER(a, b) ((a) - (b) > 0)
#define printf(...) ((void)0)
/* The menu waits for the button that opened it to be released. */
#define BUTTON_NONE 0
#define BUTTON_SELECT 1
#define BUTTON_MENU 2
#define BUTTON_SCROLL_FWD 4
#define BUTTON_SCROLL_BACK 8
#define BUTTON_REL 0x100
#define BUTTON_REPEAT 0x200
static const char *keys = "";
static int held = 3, external_power;
static bool released;
static int button_status(void) { return held ? BUTTON_SELECT : BUTTON_NONE; }
static void button_clear_queue(void) { assert(!held); released = false; }
static int button_get_w_tmo(int ticks)
{
    if (released) {
        released = false;
        return BUTTON_SELECT | BUTTON_REL;
    }
    switch (*keys ? *keys++ : 0) {
    case '+': return BUTTON_SCROLL_FWD;
    case '>': return BUTTON_SCROLL_FWD | BUTTON_REPEAT;
    case '-': return BUTTON_SCROLL_BACK;
    case 'c': return BUTTON_SELECT;
    case 'C': return BUTTON_SELECT | BUTTON_REL;
    case 'r': current_tick += 30 * HZ; return BUTTON_SELECT | BUTTON_REPEAT;
    case 'm': return BUTTON_MENU | BUTTON_REL;
    case 'w': current_tick += 59 * HZ; return BUTTON_NONE;
    case 'u': external_power = 0; return BUTTON_NONE;
    }
    current_tick += ticks;
    assert(current_tick < 1000 * HZ);
    return BUTTON_NONE;
}
#define POWER_INPUT_NONE 0
static int power_input_status(void) { return external_power; }
static void ata_sleepnow(void) { powered_off = 1; }
static void power_off(void) { assert(powered_off); longjmp(stopped, 1); }
#define LCD_WIDTH 320
#define LCD_HEIGHT 240
#define LCD_RGBPACK(r, g, b) ((r) << 16 | (g) << 8 | (b))
#define LCD_WHITE 0xffffff
#define FONT_SYSFIXED 0
#define SYSFONT_WIDTH 6
#define SYSFONT_HEIGHT 8
struct font { int unused; };
static char screen[1024];
static unsigned foreground;
static bool new_text, bar, under_bar;
static struct font *font_get(int number) { static struct font font; (void)number; return &font; }
static const unsigned char *font_get_bits(struct font *font, unsigned short c)
{
    static const unsigned char dot[SYSFONT_WIDTH] = {1};
    (void)font;
    size_t used = strlen(screen);
    assert(used + 4 < sizeof screen);
    if (new_text) {
        /* '>' on the bar, '~' gray, otherwise ' '. */
        screen[used++] = '\n';
        screen[used++] = under_bar ? '>' : foreground == 0x787878 ? '~' : ' ';
        new_text = under_bar = false;
    }
    screen[used] = c;
    return dot;
}
static void lcd_set_foreground(unsigned color) { foreground = color; new_text = true; }
static void lcd_clear_display(void) { memset(screen, 0, sizeof screen); bar = false; }
static void lcd_update(void) {}
static void reset_screen(void) { loading = 1; }
static void lcd_fillrect(int x, int y, int width, int height)
{
    assert(x >= 0 && y >= 0 && x + width <= LCD_WIDTH && y + height <= LCD_HEIGHT);
    if (width == LCD_WIDTH) {
        assert(!bar);
        bar = under_bar = true;
    }
}
static void menu_sleep(int ticks)
{
    current_tick += ticks;
    assert(held > 0 && current_tick < 1000 * HZ);
    released = !--held;
}
static void stop_sleep(const char *message) { error = message; longjmp(stopped, 1); }
static void lcd_shutdown(void) {}
static void disable_irq(void) {}
static void disable_fiq(void) {}
static void eint_init(void) {}
static unsigned ATA_IRQ_MASK, ATA_IRQ;
#define commit_discard_idcache() (handed_off = 1, longjmp(stopped, 1))
static off_t filesize(int fd) { struct stat s; assert(!fstat(fd, &s)); return s.st_size; }
static int host_open(const char *p, int flags) { return open(p + 1, flags); }
#define open host_open
struct storage_info { unsigned int sector_size; uint64_t num_sectors; };
static FILE *disk;
static unsigned sector_size;
/* The part of SysCfg that names the hardware version. */
#define SYSCFG_MAX_ENTRIES 9
#define SYSCFG_TAG_HWVR 0x48775672
struct SysCfg {
    struct { uint32_t num_entries; } header;
    struct { uint32_t tag; uint8_t data[16]; } entries[SYSCFG_MAX_ENTRIES];
};
static uint64_t fat_sectors;
static uint32_t hardware;
static int syscfg_read(struct SysCfg *syscfg)
{
    memset(syscfg, 0, sizeof *syscfg);
    syscfg->header.num_entries = 2;
    syscfg->entries[1].tag = hardware ? SYSCFG_TAG_HWVR : 0;
    memcpy(syscfg->entries[1].data + 4, &hardware, 4);
    return hardware == 1 ? -1 : 0;
}
static void storage_get_info(int drive, struct storage_info *info)
{
    (void)drive;
    if (!disk) {
        info->num_sectors = fat_sectors;
        return;
    }
    fseeko(disk, 0, SEEK_END);
    info->sector_size = sector_size;
    info->num_sectors = ftello(disk) / sector_size;
}
static int storage_read_sectors(uint64_t start, int count, void *buf)
{
    return fseeko(disk, (off_t)(start * sector_size), SEEK_SET) ||
           fread(buf, sector_size, count, disk) != (size_t)count;
}
"""

MAIN = r"""
static int check(const char *result, const char *expected)
{
    fprintf(stdout, "%s", screen);
    if (!strcmp(result, expected))
        return 0;
    fprintf(stderr, "got %s, expected %s\n", result, expected);
    return 1;
}

/* argv: expected result, options, then "fat", its sectors and the hardware version
 * (0 for none, 1 for no SysCfg), or an image path and its sector size. Options: 'M'
 * holds Center, 'N' Menu, 'H' never lets go of the button and 'P' connects power;
 * the menu's keys follow a ':'. Prints the menu's last screen.
 * Results: "ok", "apple", "rockbox" (also without a volume), "off" or the stop
 * message. */
int main(int argc, char **argv)
{
    assert(argc >= 4);
    keys = strchr(argv[2], ':');
    assert(keys++);
    size_t options = keys - argv[2];
    external_power = memchr(argv[2], 'P', options) != NULL;
    if (memchr(argv[2], 'H', options))
        held = 1 << 20;
    int button = memchr(argv[2], 'M', options)   ? BUTTON_SELECT
                 : memchr(argv[2], 'N', options) ? BUTTON_MENU
                                                 : BUTTON_NONE;
    bool hfs = strcmp(argv[3], "fat");
    if (!hfs) {
        assert(argc == 6);
        fat_sectors = strtoull(argv[4], NULL, 0);
        hardware = strtoul(argv[5], NULL, 0);
    }
    if (hfs) {
        assert(argc == 5 && (disk = fopen(argv[3], "rb")));
        sector_size = atoi(argv[4]);
    }
    if (!setjmp(stopped)) {
        bool apple = cfw_run_file(hfs, button);
        assert(!*screen || (loading && foreground == LCD_WHITE));
        return check(apple ? "apple" : "rockbox", argv[1]);
    }
    if (powered_off)
        return check("off", argv[1]);
    if (!handed_off)
        return check(error, argv[1]);
    assert(!*screen || (loading && foreground == LCD_WHITE));
    FILE *f = fopen("expected", "rb");
    assert(f);
    static unsigned char want[CFW_STAGE_END];
    size_t firmware = fread(want, 1, CFW_COMPANION_START, f);
    assert(!memcmp(staging, want, firmware));
    fclose(f);
    assert(!memcmp(iram, staging + CFW_COMPANION_START, CFW_BOOTSTRAP_BYTES));
    return check("ok", argv[1]);
}
"""

FIRMWARE, LOADER = 32769, 0x1F800
BLOCK = 4096


def host_source(text):
    """The source without its own headers, which SHIM and build() supply."""
    return "\n".join(
        line for line in text.splitlines() if not line.startswith('#include "')
    )


def boot_source():
    patch = (ROOT / "patches/rockbox/0001-cfw-file-boot.patch").read_text()
    section = patch.split("+++ b/bootloader/cfw-file-ipod6g.c\n", 1)[1]
    section = section.split("diff --git", 1)[0]
    lines = [line[1:] for line in section.splitlines() if line.startswith("+")]
    return host_source("\n".join(lines))


def build(root):
    files = [
        "hfsplus/reader.h",
        "hfsplus/reader.c",
        "bootmenu/menu.h",
        "bootmenu/menu.c",
    ]
    hfs_header, reader, menu_header, menu = (
        host_source((ROOT / "loader" / name).read_text()) for name in files
    )
    code, binary = root / "boot.c", root / "boot-test"
    code.write_text(
        "\n".join(
            [SHIM, hfs_header, reader, menu_header]
            + ["#define sleep(t) menu_sleep(t)", menu, "#undef sleep"]
            + ["#define sleep(t) stop_sleep(message)", boot_source(), MAIN]
        )
    )
    subprocess.run(
        ["cc", "-Wno-int-to-pointer-cast", str(code), "-o", str(binary)], check=True
    )
    return binary


def contents(firmware_size, loader_size):
    firmware = bytes(i * 7 & 255 for i in range(firmware_size))
    loader = bytes(i * 13 & 255 for i in range(loader_size))
    return firmware, loader


def hfs_volume(root, files):
    """A journaled HFS+ volume holding files, as raw bytes (macOS only)."""
    image, mount = root / "volume.dmg", root / "mount"
    mount.mkdir()
    subprocess.run(
        ["hdiutil", "create", "-size", "4m", "-layout", "SPUD", "-fs", "HFS+J"]
        + ["-volname", "IPOD", "-o", str(image)],
        check=True,
        capture_output=True,
    )
    subprocess.run(
        ["hdiutil", "attach", "-nobrowse", "-mountpoint", str(mount), str(image)],
        check=True,
        capture_output=True,
    )
    try:
        for i in range(300):
            (mount / f"filler-{i}.txt").write_text(str(i))
        for path, data in files.items():
            target = mount / path.lstrip("/")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    finally:
        subprocess.run(
            ["hdiutil", "detach", str(mount)], check=True, capture_output=True
        )
    raw = root / "volume"
    subprocess.run(
        ["hdiutil", "convert", str(image), "-format", "UDTO", "-o", str(raw)],
        check=True,
        capture_output=True,
    )
    disk = (root / "volume.cdr").read_bytes()
    for i in range(1, 16):
        entry = disk[i * 512 : (i + 1) * 512]
        if entry[48:57] == b"Apple_HFS":
            start, count = struct.unpack_from(">II", entry, 8)
            return disk, disk[start * 512 : (start + count) * 512]
    raise AssertionError("no Apple_HFS partition")


def small_hfs_volume(files):
    """An HFS+ volume with files in /Reprise/Firmware, the catalog one leaf node."""

    def fork(size, start):
        blocks = -(-size // BLOCK)
        return struct.pack(">QII2I56x", size, 0, blocks, start, blocks)

    def record(parent, name, data):
        text = name.encode("utf-16-be")
        key = struct.pack(">IH", parent, len(name)) + text
        return struct.pack(">H", len(key)) + key + data

    volume = bytearray(3 * BLOCK)
    records = [
        record(2, "Reprise", struct.pack(">H6xI76x", 1, 16)),
        record(16, "Firmware", struct.pack(">H6xI76x", 1, 17)),
    ]
    for name, data in sorted(files.items()):
        entry = struct.pack(">H86x", 2) + fork(len(data), len(volume) // BLOCK)
        records.append(record(17, name, entry + bytes(80)))
        volume += data + bytes(-len(data) % BLOCK)
    volume[1024:1536] = (
        struct.pack(">2sHI32xII", b"H+", 4, 1 << 8, BLOCK, len(volume) // BLOCK)
        + bytes(224)
        + fork(2 * BLOCK, 1)
        + bytes(160)
    )
    # The header node, then the leaf with its record offsets from the end.
    struct.pack_into(">8xB5xHI12xHI", volume, BLOCK, 1, 1, 1, BLOCK, 2)
    struct.pack_into(">8xbBH", volume, 2 * BLOCK, -1, 1, len(records))
    position = 14
    for i, data in enumerate(records):
        struct.pack_into(">H", volume, 3 * BLOCK - 2 * (i + 1), position)
        volume[2 * BLOCK + position : 2 * BLOCK + position + len(data)] = data
        position += len(data)
    struct.pack_into(">H", volume, 3 * BLOCK - 2 * (len(records) + 1), position)
    return bytes(volume)


def unclean(disk):
    """The disk with the volume's kHFSVolumeUnmountedBit cleared."""
    disk = bytearray(disk)
    header = disk.index(b"H+\x00\x04")
    disk[header + 6] &= ~1
    return bytes(disk)


def classic_disk(volume, firmware_type=0):
    """An iPod classic disk: MBR in 4 KiB units with the firmware partition
    first, then a 4 KiB-block partition map holding one Apple_HFS volume."""
    firmware_blocks, map_blocks = 64, 63
    volume_blocks = -(-len(volume) // BLOCK)
    data_blocks = 1 + map_blocks + volume_blocks
    disk = bytearray((8 + firmware_blocks + data_blocks) * BLOCK)
    for i, (kind, start, count) in enumerate(
        [(firmware_type, 8, firmware_blocks), (0xAF, 8 + firmware_blocks, data_blocks)]
    ):
        struct.pack_into("<4xB3xII", disk, 446 + 16 * i, kind, start, count)
    disk[510:512] = b"\x55\xaa"
    base = (8 + firmware_blocks) * BLOCK
    disk[base : base + 8] = b"ER" + struct.pack(">HI", BLOCK, data_blocks)
    for i, (start, count, kind) in enumerate(
        [
            (1, map_blocks, b"Apple_partition_map"),
            (1 + map_blocks, volume_blocks, b"Apple_HFS"),
        ],
        1,
    ):
        entry = base + i * BLOCK
        disk[entry : entry + 2] = b"PM"
        struct.pack_into(">III", disk, entry + 4, 2, start, count)
        disk[entry + 48 : entry + 48 + len(kind)] = kind
    start = base + (1 + map_blocks) * BLOCK
    disk[start : start + len(volume)] = volume
    return bytes(disk)


class BootFilesTests(unittest.TestCase):
    def run_boot(self, binary, root, expected, *disk, options=":", size=0, hardware=0):
        """Returns the texts on the menu's last screen; none when it did not show."""
        if disk == ("fat",):
            disk = ("fat", size, hardware)
        result = subprocess.run(
            [str(binary), expected, options, *map(str, disk)],
            cwd=root,
            capture_output=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        return result.stdout.decode().split("\n")[1:]

    def install(self, root, *names):
        """Exactly these of the systems' files, with what RepriseOS stages."""
        firmware, loader = contents(FIRMWARE, LOADER)
        files = {
            "Reprise/Firmware/reprise.bin": firmware,
            "Reprise/Firmware/loader.bin": loader,
            ".rockbox/rockbox.ipod": b"rockbox",
            "rockbox.ipod": b"rockbox",
        }
        for path, data in files.items():
            target = root / path
            target.unlink(missing_ok=True)
            if path in names:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
        self.expect(root, firmware, loader)

    def expect(self, root, firmware, loader):
        (root / "expected").write_bytes(
            firmware + bytes(max(0, 0xC00000 - len(firmware))) + loader
        )

    def test_fat_nested_paths_and_missing_or_invalid_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            folder = root / "Reprise/Firmware"
            folder.mkdir(parents=True)
            cases = [
                (None, None, "off"),
                (FIRMWARE, None, "off"),
                (0, LOADER, "File size out of bounds"),
                (0xC00001, LOADER, "File size out of bounds"),
                (FIRMWARE, LOADER - 1, "File size out of bounds"),
                (FIRMWARE, LOADER, "ok"),
            ]
            for firmware_size, loader_size, expected in cases:
                with self.subTest(firmware=firmware_size, loader=loader_size):
                    firmware, loader = contents(firmware_size or 0, loader_size or 0)
                    for name, size, data in (
                        ("reprise.bin", firmware_size, firmware),
                        ("loader.bin", loader_size, loader),
                    ):
                        (folder / name).unlink(missing_ok=True)
                        if size is not None:
                            (folder / name).write_bytes(data)
                    self.expect(root, firmware, loader)
                    screen = self.run_boot(binary, root, expected, "fat")
                    self.assertEqual(
                        " RepriseOS files are missing" in screen, bool(screen)
                    )
                    self.assertEqual(bool(screen), expected == "off")

    def test_menu_starts_the_system_chosen(self):
        reprise = ("Reprise/Firmware/reprise.bin", "Reprise/Firmware/loader.bin")
        rockbox = ".rockbox/rockbox.ipod"
        everything = (*reprise, rockbox)
        cases = [
            # Without a menu, and with the first entry.
            (everything, ":", "ok"),
            (everything, "M:C", "ok"),
            # A row takes three wheel events one way; repeats count.
            (everything, "M:++C", "ok"),
            (everything, "M:+++C", "rockbox"),
            (everything, "M:+>>C", "rockbox"),
            (everything, "M:++-++C", "ok"),
            (everything, "M:++++++C", "apple"),
            # The ends do not wrap.
            (everything, "M:+++++++++---C", "rockbox"),
            (everything, "M:---C", "ok"),
            # Only the release of the center button chooses.
            (everything, "M:cm", "off"),
            # Systems that cannot be started are passed over.
            (reprise, "M:+++C", "apple"),
            ((rockbox,), "M:C", "rockbox"),
            ((rockbox,), ":C", "rockbox"),
            (("rockbox.ipod",), ":C", "rockbox"),
            ((reprise[0], rockbox), ":C", "rockbox"),
            ((reprise[1], rockbox), ":+++C", "apple"),
            ((), ":C", "apple"),
            # A minute without input switches off, but not on external power.
            (everything, "M:wwC", "off"),
            (everything, "M:w+w+w+wC", "rockbox"),
            # The wheel's repeats and a press are input too.
            (everything, "M:w>w>wC", "ok"),
            (everything, "M:wcwC", "ok"),
            (everything, "MP:wwwC", "ok"),
            (everything, "MP:wwuwwC", "off"),
            # A button that stays down does not keep it on.
            (everything, "MH:", "off"),
            (everything, "M:rrrrC", "off"),
            # Only Center asks for the menu; one that opened here would switch off.
            (everything, "N:", "ok"),
        ]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            for names, options, expected in cases:
                with self.subTest(names=names, options=options):
                    self.install(root, *names)
                    self.run_boot(binary, root, expected, "fat", options=options)

    def test_menu_names_rockbox_from_its_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            self.install(
                root, "Reprise/Firmware/reprise.bin", "Reprise/Firmware/loader.bin"
            )
            name = root / "Reprise/Firmware/rockbox.txt"
            cases = [
                (None, "Rockbox"),
                (b"", "Rockbox"),
                (b" \r\n", "Rockbox"),
                (b"RockWheel", "RockWheel"),
                (b"\xef\xbb\xbf RockWheel 3.0 \r\nnotes", "RockWheel 3.0"),
                (b"Caf\xc3\xa9\tOS", "Caf???OS"),
                (b"n" * 100, "n" * 22),
            ]
            for data, label in cases:
                with self.subTest(data=data):
                    name.unlink(missing_ok=True)
                    if data is not None:
                        name.write_bytes(data)
                    screen = self.run_boot(binary, root, "off", "fat", options="M:")
                    self.assertEqual(
                        screen,
                        [" Start", ">RepriseOS", f"~{label}", "~Not installed"]
                        + [" Apple OS", " Wheel: choose    Center: start"],
                    )

    @unittest.skipUnless(
        platform.system() == "Darwin" and shutil.which("hdiutil"), "needs hdiutil"
    )
    def test_hfs_layouts_sector_sizes_and_missing_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            firmware, loader = contents(FIRMWARE * 9, LOADER + 5)
            self.expect(root, firmware, loader)
            files = {
                "/Reprise/Firmware/reprise.bin": firmware,
                "/reprise/firmware/LOADER.BIN": loader,
            }
            (root / "full").mkdir()
            (root / "partial").mkdir()
            apm, volume = hfs_volume(root / "full", files)
            _, partial = hfs_volume(
                root / "partial", {"/Reprise/Firmware/reprise.bin": firmware}
            )
            images = {
                "apm.img": apm,
                "classic.img": classic_disk(volume),
                "classic-3f.img": classic_disk(volume, 0x3F),
                "partial.img": classic_disk(partial),
                "unclean.img": unclean(classic_disk(volume)),
                "blank.img": bytes(1 << 20),
            }
            for name, data in images.items():
                (root / name).write_bytes(data)
            cases = [
                ("apm.img", 512, "ok"),
                ("classic.img", 512, "ok"),
                ("classic.img", 4096, "ok"),
                ("classic-3f.img", 4096, "ok"),
                ("partial.img", 4096, "off"),
                ("unclean.img", 4096, "ok"),
                ("blank.img", 4096, "rockbox"),
                ("classic.img", 2048, "rockbox"),
            ]
            for name, sector, expected in cases:
                with self.subTest(image=name, sector=sector):
                    self.run_boot(binary, root, expected, root / name, sector)

    def test_menu_on_hfs_and_blank_disks(self):
        firmware, loader = contents(FIRMWARE, LOADER)
        full = classic_disk(
            small_hfs_volume({"loader.bin": loader, "reprise.bin": firmware})
        )
        partial = classic_disk(small_hfs_volume({"reprise.bin": firmware}))
        broken = full.replace(b"H+\x00\x04", b"H+\x00\x09")
        cases = [
            (full, ":", "ok"),
            (unclean(full), ":", "ok"),
            (full, "M:C", "ok"),
            # Rockbox needs FAT32.
            (full, "M:+++C", "apple"),
            (partial, ":C", "apple"),
            (unclean(partial), ":C", "apple"),
            # A damaged volume is not missing files: the load says what is wrong.
            (broken, ":", "/Reprise/Firmware/reprise.bin"),
            # Without a volume Rockbox's own error follows, unless asked for the menu.
            (bytes(1 << 20), ":", "rockbox"),
            (bytes(1 << 20), "M:C", "apple"),
        ]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            self.expect(root, firmware, loader)
            for i, (disk, options, expected) in enumerate(cases):
                with self.subTest(case=i, options=options):
                    (root / "disk.img").write_bytes(disk)
                    screen = self.run_boot(
                        binary, root, expected, root / "disk.img", 4096, options=options
                    )
                    self.assertEqual("~Needs a FAT32 disk" in screen, bool(screen))

    def test_menu_marks_the_row_chosen(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            self.install(
                root,
                "Reprise/Firmware/reprise.bin",
                "Reprise/Firmware/loader.bin",
                ".rockbox/rockbox.ipod",
            )
            rows = ["RepriseOS", "Rockbox", "Apple OS"]
            for chosen, keys in enumerate(["", "+++", "++++++"]):
                with self.subTest(chosen=chosen):
                    screen = self.run_boot(
                        binary, root, "off", "fat", options="M:" + keys
                    )
                    self.assertEqual(
                        screen[1:-1],
                        [(">" if i == chosen else " ") + r for i, r in enumerate(rows)],
                    )

    def test_apple_needs_lba48_on_a_large_disk(self):
        large = 1 << 28
        cases = [
            (large - 1, 0x130100, "apple"),
            (large - 1, 1, "apple"),
            (large, 0x130200, "apple"),
            (large, 0x1301FF, "off"),
            (large, 0, "off"),
            (large, 1, "off"),
        ]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = build(root)
            self.install(root)
            for size, hardware, expected in cases:
                with self.subTest(size=size, hardware=hardware):
                    screen = self.run_boot(
                        binary,
                        root,
                        expected,
                        "fat",
                        options=":C",
                        size=size,
                        hardware=hardware,
                    )
                    refused = "~Does not support a disk this large" in screen
                    self.assertEqual(refused, expected == "off")
