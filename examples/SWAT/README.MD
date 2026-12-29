# Fly Swat

A picnic, three dishes and a table full of flies. Keep them off the food for as long as you can.

![Fly Swat in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Run `SWAT.EXE`. The mouse pointer is the swatter.

| Do this | And |
| --- | --- |
| Click, or press Space | Swat. It also starts a game and ends a pause |
| Press an arrow key | The swatter moves |
| Press P | Pause. The game also pauses by itself when you go to another window |
| Press N | New game |
| Press S | Sound off and on |
| Press Escape | Close |

| Who | Points | |
| --- | ---: | --- |
| Housefly | 10 | Lazy |
| Greenbottle | 25 | Quick, and it watches the swatter |
| Bluebottle | 50 | Takes two hits |
| Bee | 0 | Leave it alone! Hit one, and its friends take a whole dish |

Hits in quick succession count double, triple and then four times. A miss ends that. Every twelve flies a new round
starts with a fresh plate for the emptiest place, and with more and hungrier flies. The game is over when the last
crumb is gone. `SWAT.INI` keeps your best score. A Tandy plays sounds; other machines are silent.

## What is clever

- **Flies are lazy.** They sit, rub their legs, walk a few steps and dart. That is what flies do, and it means that one
  fly at most has to be drawn in a tick.
- **Two copies move a fly.** One brings the tablecloth back from memory, the other puts the fly down. Its white
  background lets the cloth show through, so it needs no mask.
- **The swatter is free.** It is a real mouse pointer, and Windows moves it. There are two sets, because pointers on a Tandy
  have 16 rows and on other displays 32.
- **One set of rules.** `GAME.H` knows nothing of Windows. The test plays whole games with it at several levels of skill,
  and that is how the rounds got their pace.

By our estimate, play keeps an EX busy about half the time. Swatting twice a second without a break asks for all of it, and
the flies slow down a little.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/SWAT --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/SWAT/RUNHOST.PY
python3 -B examples/SWAT/CURTEST.PY
python3 -B examples/SWAT/AUDIT.PY NEW-DIR/SWAT.EXE
python3 -B examples/SWAT/ART.PY
```

The second line checks the rules on any computer, the third the pointers, and the fourth looks for instructions that an 8088
does not have. The last draws all pictures again; it needs Pillow and cairocffi.
[EXLAB](../../tools/EXLAB/README.MD) explains the tools and the estimate.

This is version 2, written anew. TESTS.MD describes version 1.1, which is kept in [ACCEPTED](../ACCEPTED/README.MD). Its
full-screen path, which wrote to the screen behind Windows' back, is gone.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
