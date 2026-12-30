# Testing in the game

Run through this list before each release. Steps 1 to 15 work alone. Steps 16 and 17 need a second player.

## What you need

- A new save, or a copy of one, with hypertubes unlocked and a powered entrance.
- Materials for about ten regulators.
- A save with regulators from the previous release, for step 12.

## Steps

### 1. Build one

Find the Hypertube Regulator in the build menu, next to the other hypertube parts. Place it in the middle of a straight tube.

- The tube makes room for it and connects at both ends.

### 2. Ride without power

Ride through it before you connect any power. Then leave a gap between two tubes, build a regulator in the gap, and ride through that one too.

- Your speed doesn't change, and there is no sound.
- You never fall out of the tube.

### 3. Check the defaults

Open the window of a new regulator in the middle of a tube.

- "Both Directions" is selected, with Multiply at 2x.
- When you switch to another mode, the speed is 150 km/h.
- When you switch to "Per Direction", both directions are Multiply at 2x.

Build a new one directly on an entrance and open its window.

- "Per Direction" is selected.
- "Entering" is Multiply at 2x, and "Exiting" is At Most at 20 km/h.

### 4. Use the window

Open the window with your interact key (E by default). Click the number box and type a new value. While the cursor is still in the box, press the interact key again. Reopen the window, then close it with Escape.

- Both keys close the window.
- The value you typed is still there when you reopen it.

### 5. Try each mode

Connect a power line. Ride through in both directions with each mode: At Least, At Most, Exactly and Multiply.

- Your speed changes the way the window describes.
- You hear the entrance sound once on each ride.

### 6. Copy and paste

Copy the settings of one regulator and paste them onto another.

- The second regulator shows the same settings.

### 7. Dismantle

Dismantle a regulator in the middle of a tube. Ride through the tube, then build a regulator in the same place again. After that, dismantle a regulator together with the tubes on both sides, all at once.

- The tube closes the gap.
- When you dismantle everything together, everything stays gone. No piece of tube reappears.

### 8. Build on an entrance

Take an entrance with a tube on it. There are two ways to place a regulator between them: point at the entrance, or point at the end of the tube where it meets the entrance. Try both. Each time, ride in both directions, then dismantle the regulator.

Do this with a straight tube, a tube that curves right at the entrance, and a tube that goes to a floor hole. Then do it on a junction, and on another regulator.

- Both ways put the regulator in the same place.
- You never fall out where the parts meet.
- After you dismantle it, the tube is connected to the entrance again.

Now use an entrance without a tube. Build a regulator on it, then a tube from the regulator's other end. Ride in both directions and dismantle the regulator.

- The tube connects to the entrance.

Last, build an entrance on the free end of a new regulator. Open the regulator's window, then ride in both directions. Do it again with a regulator whose settings you changed first.

- The entrance touches the regulator without a gap and without overlapping it.
- If the regulator has no power line, its power connector disappears.
- The new regulator has the entrance defaults from step 3. The one you changed keeps your settings.

### 9. Build a row

Build four regulators in a row on a powered entrance, without power lines.

- There are no gaps between them, and none has a power connector on top.
- Each one adds 10 MW to the power use of the entrance's grid.
- Each one changes your speed, in both directions.

Dismantle one in the middle of the row.

- The ones no longer connected to the entrance now have a power connector on top.
- They have no power, so riding through them doesn't change your speed.

### 10. Build a branch or junction next to one

Point at a tube right next to a regulator and build a branch there. Then build a junction on the free end of another regulator.

- They touch the regulator without a gap and without overlapping it.
- You can ride through every arm without falling out.

### 11. Save and load

Change the settings of a regulator, then save and load. Also make a blueprint with a regulator in it, and place it.

- Both regulators have the settings you chose.

### 12. Load an older save

Load the save from the previous release.

- The regulators keep their settings, and you can ride through them.

### 13. Set each direction

On a regulator that isn't on an entrance, select "Per Direction". Set a boost for "Moving Right" and a brake for "Moving Left". Close the window, walk to the other side of the tube and open it again.

- The boost is now under "Moving Left", because you see the tube from the other side.
- Riding each way boosts or slows you as the window says.

Open the window in a few other places.

- On a tube that goes up, the directions are "Moving Up" and "Moving Down".
- When you look along the tube, they are "Moving Away" and "Moving Closer".
- On an entrance, they are "Entering" and "Exiting".

Make a blueprint of the regulator with the boost and brake. Place it twice, turning one around by 180 degrees.

- The boost and brake are turned around too.

### 14. Use Hypertube Stations

Install [Hypertube Stations](https://ficsit.app/mod/HypertubeDestinations), and travel to a named entrance on the other side of a regulator.

- You arrive at the right entrance.

### 15. Check the log

Close the game and open its log in a text editor. On Windows, it is here:

```
%LOCALAPPDATA%\FactoryGame\Saved\Logs\FactoryGame.log
```

Search for `LogHypertubeRegulator`.

- No line says `Error`. An error usually means that a game update moved something the mod uses.
- Each ride through a powered regulator has a line with your speed before and after.

### 16. Play with someone else

One of you hosts, and the other joins. The player who joined does all of this:

- Build a regulator on an entrance, and one in the middle of a tube.
- Build a branch next to a regulator.
- Change a regulator's settings, then copy and paste them.
- Dismantle a regulator.

Then you both ride through the regulators. Last, one of you opens the window of a regulator while the other dismantles it.

- You both see every change.
- The rides are smooth, and nobody jumps back to an earlier spot.
- The window closes when the regulator is dismantled.

### 17. Use a dedicated server

Repeat step 16 on a dedicated server, then check the server's log as in step 15. It is in `FactoryGame/Saved/Logs` in the server's folder.

## If something goes wrong

[Open an issue](https://github.com/nixpulvis/HypertubeRegulator/issues) with the step, what you saw, and the log.
