# Joysticks

See both sticks move, watch the buttons light up, and find out whether that old joystick is still any good.

![Joysticks in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Run `EXJOY.EXE` in Windows 3.0 real mode (`WIN /R`). No joystick at hand? `EXJOY /demo` moves the sticks by itself and
never touches the port.

| Key or button | Does |
| --- | --- |
| P, Pause | Stops and starts the readings |
| C, Calibrate | Two steps: let go and press Space, then sweep the edges and press Space |
| R | Clears the range boxes |
| Reset | The same, and forgets the calibration after asking |
| Escape | Cancels a calibration, or closes |

The gray box shows how far each stick has reached. The numbers are loop counts on this computer, not degrees, and
"none" means that no answer came. A reading does not prove that a stick is plugged in. The calibration is saved in
`EXJOY.INI`; the demo never saves.

## What is clever

- **It reads the port in one burst.** One write restarts the port, then 512 evenly spaced reads catch all four axes and
  four buttons together.
- **The sticks take turns.** Each tick moves one knob with two copies: the background comes back, the knob goes down.
- **Slow things happen slowly.** The numbers are drawn twice a second and the range boxes about once, only when they
  changed.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/EXJOY --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/EXJOY/RUNHOST.PY
```

The second line checks the decoding and calibration on any computer. [BUILD.MD](BUILD.MD) describes the capture checks and
[HWREF.MD](HWREF.MD) the hardware. [EXLAB](../../tools/EXLAB/README.MD) explains the tools.

This is version 2. TESTS.MD describes the first one, which is kept in [ACCEPTED](../ACCEPTED/README.MD). Its `/test` and
`/porttest` switches are gone.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy or with a real joystick.
