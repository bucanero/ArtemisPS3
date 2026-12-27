# GUI themes

A theme changes the images and the text color of the Artemis app. It is a folder with `.png` files, and
an optional `theme.ini`. To install one, copy its folder (e.g. by FTP) to:

	/dev_hdd0/game/ARTPS3001/USRDIR/THEMES/

Start Artemis again, and pick the theme in **Options > Theme** with left and right. It changes at once, and is
saved with the other settings when you leave the Options screen. The name shown is the folder's. `Default` is
the standard look, also used if the folder of the saved theme is no longer there.

The app comes with one, [dark](https://github.com/bucanero/ArtemisPS3/tree/master/ArtemisPS3-GUI/pkgfiles/USRDIR/THEMES/dark):
it is a complete theme, also good to start your own from (in a folder with another name, as an update of the app
installs it again).

The standard images are in [ArtemisPS3-GUI/data](https://github.com/bucanero/ArtemisPS3/tree/master/ArtemisPS3-GUI/data).

## Images

Every image is optional: the standard one is used for those that are missing, damaged, or of another size.

| File | Size | Used for |
|---|---|---|
| `bgimg.png` | up to 1920x1080 | Background, stretched to the screen |
| `titlescr_ico_xmb.png`, `titlescr_ico_cht.png`, `titlescr_ico_net.png`, `titlescr_ico_opt.png`, `titlescr_ico_abt.png` | 173x138 | Main menu: Start game, Cheats, Online DB, Options, About |
| `header_ico_cht.png`, `header_ico_opt.png`, `header_ico_abt.png` | 74x74 | Icon at the top of each screen |
| `header_line.png` | 1x74 | Line at the top (repeated) |
| `header_dot.png` | 17x74 | End of that line |
| `mark_line.png` | 1x22 | Selected row (repeated) |
| `mark_arrow.png` | 22x50 | Arrow of the selected row, and of the games with active cheats |
| `cheat.png` | 177x50 | Label of the active cheats (its text is always white) |
| `opt_on.png`, `opt_off.png` | 36x50 | On/off options |
| `edit_shadow.png` | 51x1080 | Shadow of the panel with a cheat's code or options |
| `scroll_bg.png` | 10x512 | Scroll bar |
| `scroll_lock.png` | 10x74 | Position in the scroll bar |
| `circle_loading_bg.png`, `circle_loading_seek.png` | 178x178 | "Loading" circle, and the part that turns |
| `footer_ico_cross.png`, `footer_ico_circle.png`, `footer_ico_square.png`, `footer_ico_triangle.png` | 32x32 | Pad buttons |

The Artemis logo can't be replaced.

## theme.ini

	text=F2ECE7

`text` is the color of the text (`RRGGBB`, black by default). With a light one the logo is light too, so
use it for the themes with a dark background.
