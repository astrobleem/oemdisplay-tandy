# Go back to your previous Windows setup

This page shows how to remove Windows XT and return to the Windows you had before. Choose the section that matches what you installed. R4 provides automatic undo for its first UPDATE; older packages and fresh installs need the applicable manual steps. For errors during install, see [Fix a problem](TROUBLE.MD).

## Automatic undo (R4 EX/HX package)

Use this for [WXTEXR4.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt-2026-12-27-r4/WXTEXR4.ZIP) when UPDATE saved the previous settings. For older packages or a fresh installation, use the applicable manual sections below.

Before its first install, `SETUP UPDATE` saves your `SYSTEM.INI`, `WIN.INI`,
`SETUP.INF` and `SOUND.DRV` in `C:\XTSAVE`. To go back, exit Windows and run:

```bat
C:\UNDOXT
```

Type **Y** to confirm. Each file is checked against its saved copy before and
after it is restored. If Windows had no `SOUND.DRV` before, the one this package
added is removed; a different one is kept. Your Windows XT versions of the two INI files are kept as
`C:\XTSAVE\SYSTEM.XT` and `WIN.XT`, replacing those from an earlier undo. Programs and `C:\WINXT` stay on the disk, so
`C:\SETUPXT` can install the desktop again. If your saved display was already a
Tandy mode, `UNDOXT` says so: start Windows with `DISPWIN` from `C:\WINXT`, or run
`DISPLAY` there to choose another display.

If `C:\XTSAVE` already holds files but no finished record, the install stops and
leaves the folder as it is. Move those files elsewhere, then run `C:\SETUPXT`.

`UNDOXT` cannot restore the original pre-XT desktop if an older package had
already replaced those files without a backup. R4 restores only the settings
saved when its own UPDATE first ran. A fresh installation has no previous
Windows settings to save.

Exit Windows completely before you start. Do every step from a plain DOS prompt, not from a Windows DOS box. Keep your original Windows disks nearby.

## Which section applies

- You ran R4 `SETUP UPDATE` and `C:\XTSAVE` holds its finished record: see [Automatic undo](#automatic-undo-r4-exhx-package).
- You only changed the display with `DISPLAY`: see [Drivers only](#drivers-only).
- You ran `SETUP UPDATE` or `SETUP FRESH`, and you copied your Windows folder before the install: see [Full desktop with your own backup](#full-desktop-with-your-own-backup).
- You ran `SETUP UPDATE` or `SETUP FRESH`, and you made no copy: see [Full desktop without a backup](#full-desktop-without-a-backup).

After any section, remove the files listed in [Files you can delete](#files-you-can-delete). Other adapters have their own undo steps, listed in [Other adapters with an undo](#other-adapters-with-an-undo).

## Drivers only

This route uses `DISPLAY` and Windows Setup, as described in [Windows XT drivers through Windows Setup](DRIVERS.MD). It does not replace `SETUP.INF`, the shell, the keyboard, the mouse or the sound driver. So Windows Setup is enough to go back.

To choose another Tandy profile, change to the expanded `WINXT` folder and run `DISPLAY`. Then choose the profile under **Other** and select **Complete Changes**. If you deleted that folder, extract `WXTEXR4.ZIP` again first.

To return to your original display, run `DISPLAY` from the same folder, highlight **Display**, choose your original display from the list and select **Complete Changes**. The list still has the original entries, because this route does not change `SETUP.INF`. Use `DISPLAY` rather than starting Setup directly while a Tandy display is selected: it reserves the video memory first.

Then start Windows from `C:\WINDOWS` with `WIN /R`. `DISPWIN` is only for the Tandy displays.

The driver route leaves these items behind:

- **WIN.INI, `[windows]`, `load=`.** The line may start `C:\WINDOWS\TGCLIP.EXE` (the clipboard) and `C:\WINDOWS\PAN.EXE` (panning). Remove those words. Keep any other programs on that line.
- **WIN.INI, `[UnifiedPan]`.** Delete the `Display=` and `Version=` lines. Delete the whole section if nothing else is in it.
- **SYSTEM.INI, `[boot]`, `286grabber=`.** Windows Setup normally writes the grabber for the display you choose. If the line still says `TANDYGR.GR2`, choose your display in Setup again.
- **Files.** `TANDYGR.GR2`, `PANKEY.DLL` and the panning and clipboard programs stay in the Windows folders. Delete them as listed in [Files you can delete](#files-you-can-delete), but only when your display no longer uses them.

## Full desktop with your own backup

Use this section if you copied your Windows folder before the install. The package does not make this copy for you.

1. Exit Windows to plain DOS.
2. Copy your backup back over the Windows folder. Replace `D:\BACKUP\WINDOWS` with the place where you saved the backup:

```bat
XCOPY D:\BACKUP\WINDOWS C:\WINDOWS /S /E
```

   Answer **Y** if DOS asks whether to overwrite a file.
3. Start Windows from `C:\WINDOWS`:

```bat
CD \WINDOWS
WIN /R
```

   Check that the display, the mouse and your programs are as they were.
4. Delete the files listed in [Files you can delete](#files-you-can-delete).

A backup made after an earlier XT install still holds that install. Use a backup made before the first install.

## Full desktop without a backup

Use this section if you did not copy your Windows folder before the install. The package keeps no copy of the original `SYSTEM.INI`, `WIN.INI`, `SETUP.INF` or `SOUND.DRV`. You need your original Windows disks, and you need to set the INI lines again. Some original values cannot be recovered from this package, so choose the values that Setup offers for your hardware.

Restore `SETUP.INF` first. The installed file changes the stock CGA entry. Its `cga` line now installs the Tandy 320x200 driver, `TANDY88.DRV`. If you run Setup with that file, the Tandy driver appears where the stock CGA entry was. The original file puts the stock entries back.

1. Exit Windows completely. Stay at the DOS prompt.
2. Put your first original Windows Setup disk in drive A:. Check the file:

```bat
DIR A:\SETUP.INF
```

   The original file is normally 49,046 bytes. Some disk sets have 49,095 bytes instead, and the installer accepts either size. If the file sits in a folder on the disk, add that folder to the path.
3. Copy it over the installed file:

```bat
COPY A:\SETUP.INF C:\WINDOWS\SYSTEM\SETUP.INF
```

4. Restore the original sound driver. On the Windows disks it is stored compressed, as `SOUND.DR_` or `SOUND.DR$`. Use Windows' own `EXPAND.EXE`, which is also on your original disks. The two files may be on different disks, so copy `EXPAND.EXE` to `C:\` first:

```bat
COPY A:\EXPAND.EXE C:\
C:\EXPAND A:\SOUND.DR_ C:\WINDOWS\SYSTEM\SOUND.DRV
```

   The expanded file is 3,622 bytes. Check it with `DIR C:\WINDOWS\SYSTEM\SOUND.DRV`.
5. Run Windows Setup through `DISPLAY`. A Tandy display is still selected, so the video memory must be reserved first, and `DISPLAY` does that:

```bat
C:
CD \WINXT
DISPLAY
```

   Set **Display**, **Keyboard** and **Mouse** to the entries you used before. Select **Complete Changes**, and give your original disks when Setup asks for them. Do not choose the **Tandy 1000 EX/HX (WindowsXT)** computer. The original `SETUP.INF` does not list it.
6. Fix the `[boot]` section of `C:\WINDOWS\SYSTEM.INI`. Change this line:

```
shell=TSHELL.EXE
```

   to this:

```
shell=PROGMAN.EXE
```

   Then check the `sound.drv`, `keyboard.drv`, `mouse.drv`, `display.drv` and `286grabber` lines. Setup writes them for your choices. Do not delete these lines: Windows needs each one. If a line still names a Tandy file, such as `TNDYK3.DRV`, `WHEEL.DRV`, `TANDYGR.GR2` or `TANDY88.DRV`, run Windows Setup again and choose that item. Check that `[keyboard] type=` and the `[boot.description]` lines do not name the WindowsXT computer either.

   Copy the file first: `COPY C:\WINDOWS\SYSTEM.INI C:\WINDOWS\SYSTEM.BAK`. Then use any plain-text editor. DOS 5 and later have `EDIT`. Older versions have `EDLIN C:\WINDOWS\SYSTEM.INI`: at the `*` prompt `L` lists lines, a line number edits that line, `E` saves and `Q` quits without saving.
7. Fix the `[windows]` section of `C:\WINDOWS\WIN.INI`:
   - In `load=`, remove `C:\WINDOWS\TGCLIP.EXE` and `C:\WINDOWS\PAN.EXE`, if they are there.
   - In `run=`, remove `C:\WINXT\WXTWHL.EXE`.
   - Delete the `[UnifiedPan]` section.
   - If `BorderWidth=1` is in `[windows]`, remove it only if you did not set it yourself. The compact panning profile sets it, and the package does not record an earlier value.

   Keep any other programs on those lines.
8. Start Windows from `C:\WINDOWS` with `WIN /R`. If you kept a Tandy display instead, start with `DISPWIN` from `C:\WINXT` and keep that folder. Check that Program Manager opens, the mouse works and the display is the one you chose.
9. Delete the files listed in [Files you can delete](#files-you-can-delete).

## Files you can delete

Delete these files only after Windows starts with the setup you want. First check every line in the `[boot]` section of `SYSTEM.INI` (`display.drv`, `keyboard.drv`, `mouse.drv`, `286grabber`, `fonts.fon`, `fixedfon.fon` and `oemfonts.fon`) and the `load=` and `run=` lines in `WIN.INI`. A file that any of them names is still in use. Keep it.

In the root of `C:`:

```
FIXXT.BAT   MODEXT.BAT   SETUPXT.BAT   STARTXT.BAT   START.TXT   UNDOXT.BAT
```

Keep `C:\XTSAVE`, if you have it, until you are sure you no longer need the old settings.

The folder `C:\WINXT`, with its `FILES` and `FONTS` folders. Delete the files in each folder first, then the folders. DOS 3.3 has no command that deletes a folder with its contents, so run these. Each `DEL *.*` asks first. Check the folder name, then type **Y**:

```bat
DEL C:\WINXT\FILES\*.*
DEL C:\WINXT\FONTS\*.*
DEL C:\WINXT\*.*
RD C:\WINXT\FILES
RD C:\WINXT\FONTS
RD C:\WINXT
```

In `C:\WINDOWS`:

```
TSHELL.EXE   TSINPUT.DLL   TSHELL.INI   XTTEST.COM   XTCLEAN.COM
XTPAN.EXE   XYCTL.EXE   TGCLIP.EXE   PAN.EXE   PANCFG.EXE   PANCTL.EXE   CGACTL.EXE
```

In `C:\WINDOWS\SYSTEM`:

```
TNDYK3.DRV   WHEEL.DRV   C216N6.DRV   C23216.DRV   PANCMP2.DRV   HPXY.DRV
TANDY88.DRV   TNDY160.DRV   TNDY3204.DRV   TNDY6402.DRV   TNDY6404.DRV
TANDYGR.GR2   PANKEY.DLL   CPREADY.OK
XTS6SYS.FON   XTS6FIX.FON   XTCSYS.FON   XTCFIX.FON   XTCOEM.FON
XTESYS.FON   XTEFIX.FON   XTEOEM.FON
```

Keep these files, which are part of the original Windows install or were restored in the no-backup section:

- `C:\WINDOWS\SYSTEM\CGA.GR2`. This is the original Windows file for the stock CGA grabber. Setup copies it from your own disks.
- `C:\WINDOWS\SYSTEM\SETUP.INF` and `C:\WINDOWS\SYSTEM\SOUND.DRV`.

The installer also copies your Windows disks into `C:\W30`, `C:\W30SRC` and any `C:\W30SRC02` and later folders when you use `SETUP FRESH`. Windows does not use them, and the installer never removes them. Delete them when you no longer need them, for example when you will not run `SETUP FRESH` again.

## Other adapters with an undo

These packets have their own undo steps. The steps on this page do not apply to them.

- **CGA packet.** From `C:\CGAKIT`, run `SETUP UNDO C:\WINDOWS`. See the [CGA guide](CGA.MD#change-mode-or-undo).
- **Cube screen saver shell update.** Run `CUBESET /UNDO C:\WINDOWS`. See the [Cube guide](CUBE.MD#undo-the-optional-shell-update).
- **TEXT80 text profiles.** From the TEXT80 folder, run `T80OFF C:\WINDOWS`. See the [TEXT80 guide](../downloads/experimental/TEXT80/README.MD#install-and-undo).
- **PCjr, PC1512, ColorPlus, Video II, Olivetti PC1 and Yamaha.** These use their own packets. The [display driver chooser](PLATFORM.MD) links each guide. This page does not describe their removal. If a guide has no undo step, restore your own backup.
