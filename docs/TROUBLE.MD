# Fix a problem

Find the message on your screen, or the symptom, and use the tables below. Messages are quoted exactly as the program prints them. Each program adds its own prefix: FIXXT prints `STOP:` before its message, SETUP prints `REFUSED:`, CPSET prints `CPSET:`, and RESERVE prints `RESERVE:`. When a launcher says `Startup refused` or `Video reservation failed`, read the line above it. That line usually names the real error.

## Windows will not start

Use this order. Do not start Windows without the launcher, and do not delete recovery files.

1. Read the last message above the prompt. Write it down.
2. From plain DOS, run:

```bat
C:\FIXXT
```

   This repairs the installed entries and then runs `CPSET APPLY`. When it succeeds, it prints `Repair complete. Run C:\STARTXT to start Windows XT.`
3. Run:

```bat
C:\STARTXT
```

4. If the screen is wrong, for example no color after an update, run `C:\MODEXT /320` from plain DOS for fixed 320x200 with 16 colors, and then run `C:\STARTXT`. For the optional HPXY desktop, use `C:\MODEXT /XR1`.
5. If Windows still will not start, keep every `SIMPLE.JRN`, `SIMPLE.NEW` and `SIMPLE.OLD` file that the messages name. Then see [Go back to your previous Windows setup](UNINSTALL.MD).

Also check `C:\WINXT\TROUBLE.TXT` if your package has it. It is a short copy of this page for a machine with no browser.

## Messages

### RESERVE

`RESERVE.COM` runs before Windows. The launchers stop when it reports an error. A reservation stays in place until you reboot, and there is no command that removes it. So reboot before you run it again.

| Message | What it means | What to do |
| --- | --- | --- |
| `RESERVE: need Tandy, text mode 3, BIOS 624K and DOS 3+. No reservation.` | The machine is not the supported 640 KB Tandy, the screen is not in text mode 3, or DOS is older than 3.0. | Reboot to plain DOS and run the launcher again. This package supports only the Tandy 1000 EX or HX with 640 KB. |
| `RESERVE: program loaded too high. No reservation.` | The helper loaded into the video memory area. | Reboot and run the launcher again. If it repeats, your memory layout is not the one this package supports. See [RESERVE notes](../src/tandysw/RESERVE.MD). |
| `RESERVE: DOS resize failed. No reservation.` | DOS did not let the helper shrink its own memory block. | Reboot and try again. |
| `RESERVE: unsupported or corrupt DOS arena. No reservation.` | The DOS memory layout is not the normal 640 KB layout. | Reboot and try again. If it repeats, the layout is not supported. See [RESERVE notes](../src/tandysw/RESERVE.MD). |
| `RESERVE: DOS last-fit allocation unavailable. No reservation.` | DOS did not allow the memory allocation the helper needs. | Reboot, then run the launcher before you start other programs. |
| `RESERVE: top video overlap already occupied. No reservation.` | Another program holds the video memory, or a reservation from another build is in place. | Reboot, then run the launcher before you start other programs. |
| `RESERVE: allocation or verification failed. No reservation.` | The helper could not check its memory block. | Reboot and try again. |
| `RESERVE: video reservation already installed.` | Not an error. The same reservation is already in place, and the launcher continues. | None. |
| `RESERVE: 16K video overlap reserved. Start Windows with WIN /R.` | Not an error. The reservation is in place. | None. Continue with the launcher. |

### DISPLAY and DISPWIN

These entries run from the expanded `WINXT` folder.

| Message | What it means | What to do |
| --- | --- | --- |
| `Run this entry from the expanded WINXT folder.` | A file the entry needs is not in this folder. The entry checks for `RESERVE.COM`, `OEMSETUP.INF`, `HPXY.DRV`, `FIXXT.EXE`, `TANDYGR.GR2` and `TGCLIP.EXE`. | Change to the `WINXT` folder from the ZIP and run the entry there. If files are missing, extract `WXTEXRC.ZIP` again. |
| `Usage: DISPLAY [drive: \Windows-directory]` | You gave the arguments in the wrong form, or too many of them. DISPWIN prints the same form. | Give the drive and the folder as two parts, for example `DISPLAY D: \WIN30`. |
| `Windows directory not found. Use the drive and directory arguments.` | The folder you named has no `SETUP.EXE` (DISPLAY) or no `WIN.COM` (DISPWIN). | Give the folder where Windows is installed. The default is `C:\WINDOWS`. |
| `Video reservation failed. Setup was not started.` | RESERVE failed inside DISPLAY, so Windows Setup did not run. | Read the `RESERVE:` line above, and see the RESERVE table. |
| `Video reservation failed. Windows was not started.` | DISPWIN prints this for a RESERVE failure, and also for a FIXXT failure at its grabber or panning step. | Read the `STOP:` line above it. That line is the real error. |
| `Display setup stopped. Read the FIXXT message above.` | The FIXXT step inside DISPLAY failed. | Read the `STOP:` line above it, and find that message in the FIXXT table. |

### SETUP

`SETUP.EXE` prints `REFUSED:` and then the message. Each refusal ends with `Installation stopped. Correct the error above and rerun the installer.`

| Message | What it means | What to do |
| --- | --- | --- |
| `DOS 3.3 or later is required, as for the existing XR1 installer.` | The full desktop needs DOS 3.3 or later. | Use DOS 3.3 or later. If your DOS is 3.20 or later but older than 3.3, use the [drivers route](DRIVERS.MD), which needs DOS 3.20. |
| `Usage: SETUP UPDATE C:\WINDOWS` | You gave no mode, or the mode is not `UPDATE` or `FRESH`. | Use `SETUP UPDATE C:\WINDOWS` for an installed Windows. Use `SETUP FRESH A:\` with your first original Setup disk. |
| `Exit Windows completely before running XSETUP.` | Windows is running. The program name in this text is wrong. It means `SETUP`. | Exit Windows to a real DOS prompt, not a Windows DOS box, then run `SETUP` again. |
| `SETUP UPDATE only updates Windows in C:\WINDOWS. Nothing was changed.` | Newer packages only. The full desktop supports Windows in `C:\WINDOWS`. | For Windows in another folder, use the [drivers route](DRIVERS.MD). `WXTEXRC.ZIP` does not check this: it copies its files to `C:\WINXT` and then stops. |
| `Not enough free space on C:. The desktop files were not copied.` | Newer packages only. The amount needed is on the line above. | Free that much space, then run `SETUP` again. |
| `Directory missing or not readable.` (a path follows) | The path is wrong, or the `WINXT` folder is not beside `SETUP.EXE`. | Keep `SETUP.EXE` and the `WINXT` folder together, and check the Windows path. |
| `Drive root unavailable.` | A drive is not ready, for example drive A: has no disk. | Put the disk in the drive and run the command again. |
| `Use a DOS drive:\directory path.` | The path has the wrong form. | Use a path such as `C:\WINDOWS`. |
| `Use DOS paths without spaces or wildcards.` | The path contains a space, `*` or `?`. | Use a plain path. |
| `Windows input must be separate from the installer output folders.` | You named `C:\WINXT` (or, for FRESH, `C:\W30`) as the Windows folder. | Name your Windows folder, usually `C:\WINDOWS`. |
| `Required Windows 3.0 input missing or different. Nothing in Windows was changed.` | Setup did not find the original Windows files it needs, or one of them differs from the original. | For UPDATE, check that the folder is a complete Windows 3.0 install. For FRESH, use your original Windows disks, not copies left by an earlier attempt. |
| `Cannot read Windows disk.` (a path follows) | The disk in the drive could not be read. | Check the disk, put it back in the drive, and run the command again. |
| `Windows media changed during copy.` | A disk was changed or removed while Setup copied it. | Keep the disk in the drive, then run `SETUP FRESH` again. |
| `Insert the next original Windows 3.0 Setup disk, then press Enter. Q cancels.` | Setup needs the next original disk. | Insert the disk and press Enter. Press Q to stop. |
| `Windows media gathering cancelled; rerun with the original disks to continue.` | You pressed Q at the disk prompt. | Run `SETUP FRESH A:\` again with the original disks. |
| `Cannot create a new output file; no overwrite is allowed.` (a path follows) | A file with that name is already there, from an earlier attempt. Setup does not overwrite files. | Move the named file out of the way, then run again. |
| `Write error or disk full.` (a path follows) | The disk has no room, or a write failed. | Free space on drive C:. Allow about 30 MB, as [Install the full desktop](DESKTOP.MD) says. Then run again. |
| `Video reservation failed. The guarded installer was not started.` | RESERVE failed before the installer started. | See the RESERVE table. |

### FIXXT

`FIXXT.EXE` prints `STOP:`, then the detail on the next line. The commands `C:\FIXXT`, `C:\MODEXT`, `DISPLAY`, `DISPWIN`, `SETUP` and `C:\WINXT\WINXT.BAT` all use it.

| Message | What it means | What to do |
| --- | --- | --- |
| `Exit Windows fully to plain DOS` | Windows is running. | Exit Windows, then run the command from plain DOS. |
| `Exit Windows real mode fully to DOS` | Windows real mode is still running. | Exit Windows, then run the command again from plain DOS. |
| `DOS 3.3 or later required` | The command is a full-desktop repair, and your DOS is older. | Use DOS 3.3 or later. |
| `DOS 3.20 or later required` | The DISPLAY or DISPWIN route needs DOS 3.20 or later. | Use DOS 3.20 or later. |
| `Finish stock Windows Setup first` (`C:\WINDOWS\WIN.COM` follows) | `WIN.COM` is missing, so the Windows install is not finished. | Run `SETUP` from `C:\WINDOWS` to finish Windows, then run the command again. |
| `Missing display selection` or `Empty display selection` | `SYSTEM.INI` has no usable `display.drv=` line in `[boot]`. | Run Windows Setup, choose a display, and select **Complete Changes**. Then run `C:\FIXXT`. |
| `One generic SYSTEM.DRV selection is required` or `The installed SYSTEM driver is incompatible with SOUND` | The Windows install is not the standard English Windows 3.0 real-mode install this package supports. | Use the standard install described in [Install the full desktop](DESKTOP.MD). |
| `The installed real-mode SYSTEM.DRV is incompatible` | The `SYSTEM.DRV` file in `C:\WINDOWS\SYSTEM` is not the one this package supports. | Use the standard install described in [Install the full desktop](DESKTOP.MD). |
| `A root SYSTEM.DRV shadows the supported system` (a path follows) | A `SYSTEM.DRV` file sits in the Windows folder, where Windows does not use it. | Move the named file out of the Windows folder, then run again. |
| `Root font shadows the managed SYSTEM font; preserved` | A font file with a package name sits in the Windows folder. | Move the named file out of the Windows folder, then run again. |
| `Different installed font preserved; restore the canonical font or select your custom font` or `Managed font target changed; preserved` | A font in `SYSTEM` is not the one this package installs. The installer keeps it. | Keep your font, or copy the package's font back from the `WINXT` folder. Then run again. |
| `INI line too long` | Some line in `SYSTEM.INI` (300 characters or more) or `WIN.INI` (512 or more) is too long for the installer, even if it belongs to another program. The message does not name the file. | Copy both files somewhere safe. Shorten the long line in each, then run `C:\FIXXT`. The next package leaves other programs' long lines alone. |
| `Duplicate owned section` (`windows` follows) | Usually a `run=` line in `WIN.INI` longer than about 270 characters. This package misreads it, after it has already changed `SYSTEM.INI`. | Shorten the `run=` line, then run `C:\SETUPXT`. Otherwise, make sure `WIN.INI` has only one `[windows]` section. |
| `Startup run value too long` or `Startup load value too long` | The `run=` or `load=` line in `WIN.INI` has no room for this package's own entry. | Shorten that line, then run `C:\FIXXT`. |
| `Protected target` (a path follows) | The named file is read-only, hidden or a system file. | If it is yours to change, run `ATTRIB -R` on it, then run again. |
| `Missing regular file` (a path follows) | A file the installer needs is missing. | Run `C:\FIXXT`. If the message returns, extract `WXTEXRC.ZIP` again and rerun `SETUP UPDATE C:\WINDOWS`. |
| `Finish pending Windows transaction first` or `Finish pending SYSTEM transaction first` | An earlier copy was interrupted. | Run `C:\FIXXT` from plain DOS, then run `DISPLAY` or `DISPWIN` again. |
| `Panning helper needs repair` (a path follows) | The startup check found a missing or changed panning file. | Run `C:\FIXXT` from plain DOS. |
| `Expected one boot section` or `Malformed INI section` or `Duplicate intended INI setting` | `SYSTEM.INI` has a repeated or broken section or setting. | Make each setting appear once, and keep one `[boot]` section. Keep a copy of the file first. |
| `Owned entries or payloads need FIXXT REPAIR` | The check that `C:\STARTXT` runs found a difference. | Run `C:\FIXXT` from plain DOS. |
| `TGCLIP startup token needs repair` or `Owned panning startup token/BorderWidth needs repair` | A startup line in `WIN.INI` does not match the package. | Run `C:\FIXXT` from plain DOS. |
| `Required directories missing` (a path follows) | The Windows folder, its `SYSTEM` folder or the `WINXT` folder is missing. | Check the paths. The defaults are `C:\WINDOWS` and `C:\WINXT`. |
| `Separate absolute DOS paths required` | The two folders are not both full paths, or they are the same folder. | Give two full paths, for example `C:\WINDOWS C:\WINXT`. |
| `Unknown option` (the option follows) | The command has an option FIXXT does not know. | Run `C:\FIXXT` without options. To change the display, use `C:\MODEXT /320` or `C:\MODEXT /XR1`. |
| `Not enough free space for checked temporary writes` | The drive with the Windows folder needs room for temporary copies. The message does not give the amount. | Free space on that drive, then run again. |
| `Cannot create new file` (a path follows) | A temporary file from an earlier attempt is still there. | Do not delete it. Run `C:\FIXXT` from plain DOS, which recovers the temporary files. |
| `Unowned temporary file` or `Unknown temporary replacement` | A `SIMPLE.JRN`, `SIMPLE.NEW` or `SIMPLE.OLD` file is in a folder and was not made by this package. | Do not delete it. Keep the folder as it is, then ask for help with the exact text. |
| `Write failed (disk full?)` | The disk is full, or a write failed. | Free space and run again. |
| `Repair stopped at the stated error. Keep its temporary files for recovery.` | This is the text of `C:\FIXXT` after a failure. | Read the `STOP:` line above it. Keep the `SIMPLE.*` files. |
| `Profile repair stopped. Read the stated error.` | This is the text of `C:\MODEXT` after a failure. | Read the `STOP:` line above it. |
| `Windows Setup is missing` (a path follows) | DISPLAY found no `SETUP.EXE` in the Windows folder. | Give the folder where Windows is installed, for example `DISPLAY D: \WIN30`. |
| `Replace only SYSTEM\HPXY.DRV from this source? [y/N]` | This is a question, not an error. It appears after Windows Setup when HPXY was already selected. | Type **Y** to replace only the HPXY driver file. Press Enter, type **N**, or leave the input empty to keep the installed driver. |

### CPSET

`CPSET` prints `CPSET:` and then the message, followed by `No unsafe fallback was attempted.` It runs inside `C:\FIXXT` and `C:\WINXT\WINXT.BAT`.

| Message | What it means | What to do |
| --- | --- | --- |
| `CPSET: Exit Windows completely.` | Windows is running. | Exit Windows to plain DOS. |
| `CPSET: Complete automatic Computer registration first.` | The Tandy Computer entry is not registered yet. `C:\STARTXT` stops here. | Run `C:\FIXXT` from plain DOS, then `C:\STARTXT`. |
| `CPSET: Prepared Windows XT Setup metadata differs; run FIXXT.` | `SETUP.INF` in the Windows folder is not the file this package expects. | Run `C:\FIXXT`. If the message comes back, report it with the [bug report form](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=bug-report.yml). |
| `CPSET: Computer is not the generic DOS or WindowsXT profile.` | The Computer type in Windows Setup is neither the generic type nor the WindowsXT type. | Run Windows Setup, choose **Computer: Tandy 1000 EX/HX (WindowsXT)** as the install instructions say, then run `C:\FIXXT`. |
| `CPSET: Non-generic system/sound/communications selection.` | `SYSTEM.INI` names a system, sound or communications driver that this package does not support. | Use the standard install described in [Install the full desktop](DESKTOP.MD). |
| `CPSET: Unknown keyboard selection.` | The keyboard entry is neither the stock keyboard nor the Tandy keyboard. | Choose the stock keyboard or the Tandy keyboard in Windows Setup, then run `C:\FIXXT`. |
| `CPSET: Keyboard in Windows root makes driver lookup ambiguous.` | A keyboard driver file is in `C:\WINDOWS`, where it does not belong. | Move any `KEYBOARD.DRV` or `TNDYK3.DRV` from `C:\WINDOWS` to `C:\WINDOWS\SYSTEM`. |
| `CPSET: Unsupported SYSTEM.INI content.`, `CPSET: Malformed SYSTEM.INI section.`, `CPSET: Need exactly one [boot] section.` or `CPSET: Missing or ambiguous Computer description.` | `SYSTEM.INI` is damaged or unusual. | Restore it from your backup, or correct it by hand. |
| `CPSET: Unknown lean mode.` | You used a mode this package does not have, such as `RESTORE` or `VERIFY`. | Use `APPLY`, `PREFLIGHT`, `CHECK` or `READY`. To undo the package, see [Go back to your previous Windows setup](UNINSTALL.MD). |
| `CPSET APPLY\|PREFLIGHT\|CHECK\|READY C:\WINDOWS [/BACKUP] [/VERIFY]` | You gave the wrong arguments. | Use the form shown, for example `CPSET APPLY C:\WINDOWS`. |
| `CPSET: Use C:\WINDOWS or another absolute 8.3 directory.` and similar path messages (`Use 8.3 directory names.`, `Use a simple DOS path without dots or spaces.`, `Absolute path required.`, `Parent-relative paths forbidden.`) | The Windows path does not follow the rule the message names. | Use a plain path such as `C:\WINDOWS`. |

### STARTXT and the install launchers

| Message | What it means | What to do |
| --- | --- | --- |
| `Startup refused. Run C:\FIXXT from plain DOS to repair the named entries.` | A check in `C:\STARTXT` failed. The line above names the step (RESERVE, CPSET or FIXXT). | Read that line. Then run `C:\FIXXT`, then `C:\STARTXT`. |
| `Prepared Windows XT source or owned Windows 3.0 media is missing.` | The install could not find the package files or your Windows 3.0 files. | Extract `WXTEXRC.ZIP` again with its folders intact. Keep `SETUP.EXE` beside the `WINXT` folder. |
| `Installation stopped. Read the actual error; Windows was not started.` | The install step stopped. | Read the error above it, then use the table that matches it. |

### Any file message

| Message | What it means | What to do |
| --- | --- | --- |
| `File size/CRC differs from release.`, `Repair source size differs`, `Fixed display source identity differs`, `The canonical SOUND.DRV source is missing or damaged` and other messages that say a file is damaged, changed or a different identity | A file in the package, or one the installer copies from your Windows files, is not the one the installer expects. | Extract the ZIP again: a file is damaged or from another version. Keep the complete folder. If the message returns, report it with the [bug report form](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=bug-report.yml). |

## Symptoms

| Symptom | Cause | What to do |
| --- | --- | --- |
| A dialog is cut off at 160 pixels wide. | At 160 pixels, many ordinary Windows dialogs do not fit. [Windows XT drivers](DRIVERS.MD) says so. | Choose a wider profile: 320x200 with 16 colors, or 640x200 with 4 or 2 colors. |
| A dialog is cut off at 320 pixels wide. | Common controls stay readable at 320 pixels, but a dialog larger than the screen still clips. | Use HPXY panning: Ctrl+Alt+arrows moves the 320x200 view over the 640x256 desktop. Or use a 640x200 profile. |
| The mouse does not work after a full install. | The full install selects the serial wheel mouse driver for COM1 with IRQ4. PS/2, USB and PicoMEM mice are not supported by this driver. | Connect a serial mouse to COM1. Changing the mouse later is not a supported way to keep the full configuration. See [Install the full desktop](DESKTOP.MD). |
| There is no color after `SETUP UPDATE`. | UPDATE keeps the display you had. It does not switch to 16 colors. | From plain DOS, run `C:\MODEXT /320`, then `C:\STARTXT`. For HPXY, run `C:\MODEXT /XR1`. |
| The desktop has scrolled away. | The panning desktop moved the view. | Press Ctrl+Alt+Home to return home, to the top left. To turn panning off for the next session, run `PAN OFF` inside Windows. |
| Windows are off screen. | A panning view moved, and the window is outside it. | Press Ctrl+Alt+End to bring the active window into view, or Ctrl+Alt+Home to return home. The [panning guide](PANNING.MD) lists the controls. |
| DISPWIN says `Video reservation failed`, but the reservation is fine. | DISPWIN prints this line for FIXXT errors too. | Read the `STOP:` line printed just above it. |
| A fresh install stalls, or it refuses the original floppies. | The latest original Windows Setup attempt stalled during hardware detection. The current SETUP.EXE also requires four zero-byte volume-label entries (`WIN30DIS.K01` to `WIN30DIS.K04`), which real disks cannot supply. Commit 36bb2c1 removes them, but that fix is not in the published pack. See [Install the full desktop](DESKTOP.MD). | Install Windows 3.0 with your own Windows Setup first. Then run `SETUP UPDATE C:\WINDOWS`. |
| On an Amstrad PPC512, the 160x100 CGA mode flickers. | The released CGA driver blanks the video while it updates the screen, to prevent snow. A tester reported that a non-blanking test driver stopped the flicker, but this is experimental. [Issue 222](https://github.com/astrobleem/oemdisplay-tandy/issues/222) has the report. | Use 640x200 monochrome, which the tester found usable on the external monitor. To try the experimental kit, read its instructions first and keep a full backup. The [160x100 kit](https://github.com/astrobleem/oemdisplay-tandy/tree/490f091bd51106c69d6047ed4ca9c60044e80298/downloads/PPCUI) is not part of the released CGA package. On some CGA cards, screens may show snow with the non-blanking driver. |
