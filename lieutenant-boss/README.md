# Lieutenant Boss

[![Video of Lieutenant Boss](video/preview.webp)](video/lieutenant-boss.mp4)

[Watch the video, with sound](video/lieutenant-boss.mp4)

For OpenRAC 1.2.0 or later (mod API 1.42), Ratchet & Clank, NTSC-U, macOS on Apple silicon.

Drek's robot lieutenant on Eudora no longer runs away. The original scene is cut at the end of
Clank's karate, and the fight starts there.

## How to reach the fight

Play Eudora to the round room at the end of the lieutenant's path and enter it. The original scene
plays up to the end of Clank's karate, and the fight starts. The game gives the infobot and opens the
next planet at that moment, as if the rest of the scene had been passed, so the adventure is never blocked; its
film and the talk that goes with it come after the fight. The door is shut from the start of the fight to the end of
that talk, and opens as the player has the controls again. After a death the player is put straight back in front of him, without the scene.
Leaving the room by any other means ends the fight; coming back starts it again. If you lose, only the
fight starts over.

## The fight

He stands at the back of the room and only steps a little to
his left and right. He never charges. When a line or a circle lights up, that is where the blow lands.
The best time to hit is just after a heavy blow, while he gets back on guard: it hurts him half as much again.

1. **Phase 1**: ground slams, one or two in a row (jump over each ring); lobbed bombs (leave the red
   circles); a stamp that opens a line of blasts along the ground (step aside when the line lights up);
   punches if you stay close.
2. **Phase 2**: more of each in a row, and now and then a leap at the player, after which he jumps back to
   his place. Then he raises a shield, his bar turns blue, and he calls small robots with a saw on
   each arm, three times: the first group comes together, the others one by one. Destroy them
   all and the shield falls; he takes up the fight at once. At a third of his health he raises it a second
   time: the robots come in two groups, one more in the first and closer together, and his bombs are quicker.
3. **Phase 3**: the second shield falls and he overheats, then does more of each in a row, and the stamp opens three lines at a time.

The mod adds no crates, no name and no text: only the health bar.

## After the fight

He staggers, falls on his knees, then on his belly. The infobot peeps out from behind him, comes
to the camera and opens its screen until it fills the picture. The game's own film plays there, then the
screen folds up from the same place and Ratchet and Clank have their original talk, with him lying behind.
A or Start passes the fall, Start the film and the talk. This plays the first time he is beaten.

The health bar follows the plan of the last fight against Drek: same place, same size, green to red.
The game holds Drek's own bar only in his level, so this one is drawn for the mod.

## Settings

| Setting | Values | Default |
| --- | --- | --- |
| Lieutenant Boss | on, off | on |
| Difficulty | easy, hard, brutal | hard |
| Fight him again | on, off | off |

## Known limits

- His moves (stance, steps, blows) are made for this mod on the game's own model, with angles
  measured on him in the original scene as guides. His feet stay where they are put on the ground until he lifts
  them; the saw robots and the
  explosions are the game's.
- The sounds are made by a script for this mod: they are not the game's.
- The camera is never touched during the fight. His end is a short film: two still shots, no zoom and no shake;
  A or Start passes it. If the camera cannot be had, he falls in the game's own view.

## Building

`tools/make_assets.py` makes the sounds and the effects, `tools/make_bar.py` the health bar (Python,
NumPy, Pillow). Nothing in `assets/` comes from the game. The build is the one of the whole repository:
see the [main README](../README.md).

Licence: GPL-3.0-or-later.
