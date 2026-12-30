# Live CarPlay tile

Experimental, and off by default. New in 1.0.18.

CarPlay stays visible and usable in the open tile on the home screen, and not only on the whole screen.

<img src="live-tile-setting.png" width="380" alt="Settings, General: the switch Live CarPlay tile is on">

1. Stop the receiver and open the settings with the gear at the top right.
2. Under **General**, turn on **Live CarPlay tile (experimental)** and tap **Done**.
3. Connect as usual. To open the whole screen from the tile, use the button at the top of the CarPlay dock.

The iPhone draws two layouts on the centre display: 748 × 856 for the whole screen, shown point for point, and 912 × 484 for the tile, shown as
748 × 397. The larger picture for the tile keeps icons and letters the same size on the whole screen. The map on the driver display keeps its own stream.
The radio keeps the touches in the upper part of the tile. The app's title covers that part, and every touch below it goes to the iPhone.

When the radio moves the app between its open tile and the whole screen, the receiver asks the phone to redraw in the new space.
The CarPlay dock can also ask to expand or go Home. Home may close all four tiles. In that case, open the CarPlay tile again to see the smaller picture.
A closed tile only shows the app's name and icon.

It is an experiment: try the dock button, the smaller picture and the touch in a parked car first.
If the phone refuses the smaller area, the usual full-screen button stays available. If a change times out without a matching
video configuration, the receiver asks once for the full area and stops resizing for this connection. The full-screen picture
stays available. Touch pauses until the phone confirms the full area. If needed, stop the receiver, switch the option off and reconnect.
