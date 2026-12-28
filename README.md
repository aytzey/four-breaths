# Four Breaths

A calm city builder with deep crafting. Four stubborn old folks, of fire, water, earth and air, come back to one valley and learn to live side by side again; you make room for them and make their things with your own hands. Nobody dies, nobody leaves, nothing is lost. For Linux; made with Unreal Engine 5.8 and C++. (Working title: Dört Nefes.)

## How to play

1. Drag with the right mouse button to wander, with the middle one to turn; the wheel goes near and far. On the keyboard: **W A S D**, **Q E**, **Page Up** and **Page Down**.
2. **B** opens the drawer of buildings. Pick one, **R** turns it, click to set it down. Two houses first, then work for the people in them.
3. Everybody finds something to do: they gather, work, carry, eat, talk and sleep. Click a person or a house to hear what is missing.
4. Buildings breathe out fire, water, earth or air. **Tab** shows it on the ground; where two breaths meet, something good happens.
5. The stars over people's heads are wishes (**K**). Granting them brings a folk closer, and that opens new buildings.
6. **C** is the workshop: put matter on the stone, work it with a technique, see what becomes of it. Trying costs nothing.
7. The notebook (**J**) keeps what you found and gives riddles for what you did not.
8. What you make can stand in the street, help in a workshop, be given away or be copied by a workplace.
9. **Space** stops time, **1 2 3** let it run faster, **F** hides everything for a picture, **Ctrl+Z** takes back the last thing you built, **Esc** closes a page or pauses.
10. The valley saves itself every day and when you leave. There is no hurry.

## Installing

    tools/ue.sh pack      # makes the finished game in dist/Linux (4 minutes, on the machine with the engine)
    tools/kur.sh          # puts it into ~/Games/FourBreaths and into the application menu; run it again after every pack

Valleys lie in `~/.local/share/dort-nefes` (the save, the one before it in `.before`, whatever could not be read in `.old`), settings in `~/.config/Epic/Nefes`. The game sends nothing to anybody and needs no network.

## Building and testing

    tools/test.sh         # the core alone, with g++ and sanitizers, and its tests
    tools/ue.sh build     # the game in the editor; import, shot and pack: see the head of the file
    tools/vega.sh <tape>  # plays a tape (docs/BANT.md) in the finished game on this laptop's graphics and measures it
    tools/land.sh         # tests, builds and brings the branch of a worktree into main

## Where things are

| | |
|---|---|
| `engine/Source/Nefes/Core` | the whole game in plain C++20, without Unreal; its tests beside it |
| `engine/Source/Nefes/{Game,World,Life,UI,Audio}` | how it is held, seen, heard and touched |
| `data/*.json` | goods, techniques, buildings, people, wishes, letters: everything that is a list |
| `art/mesh`, `assets` | models, pictures, sounds; `engine/Tools/import.py` brings them into the engine |
| `docs/TASARIM.md` | the design (Turkish); `docs/ENGLISH.md` the names and the tone, `docs/CREDITS.md` whose work is in it |
