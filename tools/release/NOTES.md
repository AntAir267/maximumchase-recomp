# Maximum Chase for Linux, 0.1.0-alpha

**This is an early alpha: nobody we know of has played it from start to finish.** It sets itself up from
your own copy of the game, and every stage starts. Expect problems beyond that, and please report them.

## What you need

- Your own copy of the US Xbox release, *Maximum Chase (USA)*: a disc image, or a folder with the disc's files.
  Other releases (Japan, prototypes) are refused. The download contains no part of the game.
- 64-bit Linux from 2024 or later (glibc 2.38 or newer), and a graphics card with a working Vulkan driver.
- About 4.5 GB of free space: 3.5 GB for the game's files, and 1 GB for setup to work in.
- Time for setup, once: about 7 minutes on a fast PC, 10 or more on a slower one. Later starts skip it.
- A controller. A keyboard should work too, but nobody has tried playing with one.

## What works

In our own test runs, on AMD and NVIDIA graphics:

- The logos, the title screen, the live-action films and the menus.
- The first stage: city, traffic, driving, crashes, the meters, and the menu after a lost chase.
- Every later stage starts and runs, the gunfights too, with no crash (NVIDIA; on AMD only stages 5 and 10 so far),
  except on one PC: see Known problems.
- Music and film sound.
- Steam Deck: stages 1, 5 and 10 run at about 30 frames a second, in widescreen too.
- New: widescreen chases (16:9 or 16:10). Off at first; it's **WIDESCREEN** on the new **DISPLAY SETTING** page
  under OPTION (or **Aspect ratio** in the settings overlay), and needs a restart. Menus and films stay 4:3.
- New: **QUIT** on the main menu. Press A twice.

The settings overlay opens with Back + Start on a controller, or F1.

## Not tested

- Winning a chase, going on to the next stage, and the ending. Our test runs started each stage by itself and
  barely drove, for a minute or less, so most ended in a lost chase.
- Saving, and carrying on from a save.
- A second controller, and the picture codes under OPTION.

## Known problems

- On one of our test PCs (GeForce RTX 3060) the picture often freezes and the game then closes, with "the graphics
  device is lost" in its log. It happened in more than half of our runs there, with three copies of the game running
  at once; we haven't tried a single copy there. Older builds do it too. We haven't found the cause, and haven't
  seen it on our other machines. If it happens to you, please tell us your graphics card and driver version.
- In widescreen, the two meters at the top have black boxes behind them. That is the game's own artwork.
- The first time you play a stage, the picture can freeze while the game prepares its graphics: up to 3 seconds
  on a Steam Deck, and about 9 seconds in all on a laptop with NVIDIA graphics, on the white screen just before the
  first chase. Give it a moment; later plays of that stage are smooth.

## Reporting a problem

Say which stage you were in, what you did and saw, and your graphics card. Please don't attach files from the game.
