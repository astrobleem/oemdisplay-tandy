# Ovals

A screen saver made of nothing but moving ovals. It ships with Windows XT as `ORBITS.EXE`.

![The ribbons scene](SHOTS/RIBBONS.PNG)

| Globe | Vortex |
| --- | --- |
| ![A turning wire globe](SHOTS/GLOBE.PNG) | ![Nested ovals in a vortex](SHOTS/VORTEX.PNG) |

| Tunnel | Bouncing ball |
| --- | --- |
| ![Rings receding into a tunnel](SHOTS/TUNNEL.PNG) | ![A ball with its trail](SHOTS/BALL.PNG) |

## Run it

Choose it in **System > Screen saver**, or run it yourself. Any key or the mouse ends it.

| Command | Meaning |
| --- | --- |
| `ORBITS` | All five scenes, one after the other |
| `ORBITS /E0` to `/E4` | One scene: ribbons, globe, vortex, tunnel, ball |
| `/N2` `/N4` `/N8` `/N16` | How many rings (8 unless you say otherwise) |
| `/V1` `/V2` `/V3` | Speed |

`TSHELL.INI` holds the same settings under `[Orbits]`: `Effect`, `Cycle`, `Rings` and `Speed`.

## How it stays light

- Each step moves one oval: draw it again in XOR to erase it, then draw it in its new place. No
  picture buffer, so it needs almost no memory.
- Level ovals use the driver's own Ellipse. Tilted ones are 33-point outlines from a
  64-entry sine table, in whole numbers only.
- It draws through Windows, never into the screen memory, so it runs on every display driver.

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/OVALS --name ORBITS --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
```

See [EXLAB](../../tools/EXLAB/README.MD) for the tools. `FXPRO.C` is a separate test program for the
Tandy display driver, and the `TEST*.PY` files check the scenes on any computer.

The pictures come from a build of this source, run in 320x200 with 16 colours under Wine.
