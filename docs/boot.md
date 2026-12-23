# Boot sequence

Buttons held at startup select the system:

| Controls | System |
| --- | --- |
| No buttons | RepriseOS |
| Menu or Hold switch | Original Apple OS |
| Play/Pause | Rockbox |
| Center | The boot menu |
| Previous | RepriseOS without extensions |

The patched Rockbox bootloader reads all but the last; RepriseOS reads Previous
once it has started.

## Boot menu

To open it, restart with Menu and Center, let go when the screen goes black, and
hold Center until the menu shows. It also opens on its own when
`/Reprise/Firmware/reprise.bin` or `loader.bin` is missing. Turn the wheel to
choose RepriseOS, Rockbox or Apple's firmware, and press Center to start it. After a
minute without input on battery power the iPod switches off.

An entry that cannot be started is gray and says why:

- RepriseOS without its two files.
- Rockbox without `/.rockbox/rockbox.ipod` or `/rockbox.ipod`, and on HFS+ disks.
- Apple's firmware on a disk of 128 GiB or more, on an iPod whose NOR firmware has
  no 48-bit addressing and would damage the disk. Holding Menu at startup skips
  this check.

Builds of Rockbox share the `/.rockbox` folder, so the menu lists one. Its name is
the first line of `/Reprise/Firmware/rockbox.txt`, up to 22 ASCII characters, or
"Rockbox" without that file.

## After a crash

RepriseOS shows "We ran into an error" and the path of a crash report. Press
Center briefly to restart; holding it opens the boot menu, where starting RepriseOS
also saves the report. The report is saved to `/Reprise/Crashes/<report-id>.txt` at
the next start and holds the saved registers and a short piece of the stack.
Attach it when you open an issue. Holding Menu and Center, or a flat battery
before the next start, loses the report. A crash early in startup shows the
register screen and saves no report. Center restarts there too.

A crash inside an extension names it on the screen and in the report, with the
extension's repository as the place to open an issue. A crash in RepriseOS
itself points to the RepriseOS issues. The extension is skipped at every start
until its `.rvx` file changes: replace it with another build, or delete it,
start once and copy it back. Holding Previous while RepriseOS starts loads no
extension for that start. The memory rules and the disk wake apply on that start
too.

## RepriseOS boot

```mermaid
sequenceDiagram
    actor User
    participant RB as Rockbox bootloader (NOR)
    participant Disk as iPod disk
    participant Companion as loader.bin (RAM)
    participant Apple as Apple startup and drivers
    participant OS as OSOS + CFW payload

    Note over User,RB: Power-on/reset reaches the installed bootloader
    opt Center, or RepriseOS files missing
        RB->>User: Show the boot menu
        User->>RB: Choose a system
    end
    alt Menu/Hold switch
        RB->>Apple: Enter original Apple boot path
        Note over Apple,OS: Boot original Apple OS
    else Play/Pause
        RB->>Disk: Load Rockbox
        Note over RB,Disk: Start Rockbox
    else No buttons
        RB->>Disk: Read /Reprise/Firmware/reprise.bin and /Reprise/Firmware/loader.bin
        Disk-->>RB: Files staged in RAM
        RB->>Companion: Copy bootstrap to internal RAM and enter it
        Companion->>Apple: Run patched PreEfi startup
        Apple->>Apple: Initialize hardware and dispatch DXE drivers
        Apple->>Companion: Intercept handoff before normal boot selection
        Companion->>Companion: Present staged OSOS as a RAM-backed file to Bds
        Companion->>Companion: Load OSOS and copy the 960 KiB payload reservation into place
        Companion->>OS: Enter OSOS with Apple's boot context
        OS->>OS: Native code calls CFW through patched hooks
    end
```

The companion adapts Apple's startup and image-loading path to the decrypted
firmware. Its Apple code patches live in RAM. Compatible companion, OSOS, and
bootloader builds share the file-loading and memory interface.

## Current memory layout

The payload starts at `0x08b3c000` and takes up to 960 KiB. The OSOS patch
starts Apple's heap at the end of the linked payload, rounded up to 4 KiB. The
companion copies the appended payload into that reservation.

Native driver initialization matters: Rockbox disk reads do not establish
that Apple's ATA and OSOS state are initialized. The companion resumes DXE
dispatch, then intercepts the transition to Bds selection. See [NOR drivers](nor.md)
and [OSOS relocation](osos.md).
