# ArtemisPS3
An Open Source Playstation 3 Hacking System created under the [Project Artemis initiative](http://www.gamehacking.org/artemis)

Your PS3 must be running a CFW with Cobra/Mamba and PS3MAPI, or PS3HEN (DEX and CEX supported)!
------

Installing Artemis PS3
------
*	Download the [latest Artemis PS3 package](https://github.com/bucanero/ArtemisPS3/releases)
*	Install it onto your PS3 (method to install depends on your CFW)

Installing cheat codes
------
*	Choose between installing the `.ncl` files on a flash drive or in the Artemis installation directory
*	For the flash drive make a new folder on the root called `USERLIST`
	*	Inside the folder place any `.ncl` files inside it
	*	Insert the usb drive into the right usb slot of your PS3 and launch Artemis PS3
*	For the installation directory method launch an FTP server on your PS3 (multiman)
	*	Navigate to `/dev_hdd0/game/ARTPS3001/USRDIR/USERLIST/`
	*	Place any `.ncl` files inside the folder and launch Artemis PS3

Using Artemis
-----
*	Launch Artemis from the XMB and select your codes
*	Once you have selected your codes press **X** on Start in the main menu
*	You should hear a single beep (if you hear three, the plugin could not be loaded: check that Cobra/Mamba and PS3MAPI are running)
*	Artemis shows how to open its menu, and closes
*	Launch the game
*	In game, press the **PS** button to open the in-game XMB, then pick **Cheats** in the **Artemis** folder of the Game column (or press **L1 + R1**) to open the Artemis menu
	*	**Up/Down** selects an entry, **X** runs it, **O** closes the menu
	*	**Attach to the game** writes every cheat that is on; **Detach from the game** stops writing
	*	Each cheat can be `OFF`, `ON` (written once) or `CONST` (written again every 100 ms): **X** cycles through them, **Left/Right** step down/up
	*	Turning a cheat `OFF` while attached puts the game's own values back, where the game hasn't changed them since
	*	**START** attaches and **SELECT** detaches, as shortcuts while the menu is open
	*	**Source** shows the cheat list in use: the codes picked in Artemis (`art.txt`), or one of the cheat files for the running game; **X** opens the list of files to pick another
*	A few seconds after the game starts, a notification reminds you of the **PS** then **L1 + R1** combo. To skip it, turn off **In-Game Start Notification** in the Options menu
*	To attach without opening the menu, as in older versions, turn on **Enable Legacy Hotkeys** in the Options menu. In game, hold **START** for a second to attach and write the picked codes, and hold **SELECT** for a second to detach. The game also receives those buttons
*	To use the cheats picked in Artemis with another tool instead (such as webMAN MOD), turn off **Use Artemis Cheat Plugin** in the Options menu

Finding new cheats
-----
The **Finder** tab looks for a number in the running game's memory, such as your lives, ammo or money, so you can change it and make a cheat.

*	In game, pick **Cheat Finder** in the **Artemis** folder of the XMB's Game column, or open the Artemis menu and switch to the **Finder** tab with **L1**/**R1**
*	On **Number to find**, press **X** and enter the number you see in the game: **Left/Right** picks a digit, **Up/Down** changes it, **X** accepts
*	Pick **Search**. There can be thousands of matches
*	Go back to the game and make the number change, for example by losing a life
*	Open the menu again, set the new number (**Left/Right** takes one off or adds one) and pick **Search in the matches**
*	Repeat until only a few matches are left. They're listed with the number the game has there now
*	Press **X** on a match to change it, and check in the game if it's the right one
*	Press **Triangle** to save it as a cheat, with the number you want it to write
*	To use it, go to the **Cheats** tab, open **Source** and pick the file with **(found)** in its name. It's also in the app's Cheats list, where you can give it a better name (see [below](#editing-or-renaming-a-cheat))

Tips:
*	If the number isn't found, pick **New search** and try another **Size**. Most games use 4 bytes, but small numbers can use 2 or 1
*	Changing the wrong match can freeze the game, so save your progress first, and don't do this while playing online
*	In some games a found cheat stops working after a restart, because the game keeps the number in a different place each time

Trophies
-----
*	With a game running, pick **Trophy Unlocker** in the **Artemis** folder of the XMB's Game column, or open the Artemis menu, switch to the **Trophies** tab with **L1**/**R1** and press **X** to load them
*	The screen lists the game's trophies with their grade; unlocked trophies have a star, locked ones are dimmed
*	Select a locked trophy and press **X**, then **X** again to confirm: the system shows its own trophy pop-up
*	**Triangle** shows the selected trophy's description, **O** closes the menu
*	The platinum trophy can't be selected: the system awards it with the last trophy
*	An unlocked trophy can't be locked again from the game

Editing or renaming a cheat
-----
*	In the cheat list, press **Triangle** on a cheat to view its code
*	Move to a line and press **X** to edit it with the on-screen keyboard. A code line has a type, an address and a value: to change the cheat, change the value and keep its length
*	Values are in hexadecimal. For example, 99 is `63` and 50 is `32`, so to get 50 lives instead of 99, change `00000063` to `00000032`
*	Press **Triangle** to rename the cheat. The name can't have the characters `#`, `{` or `}`
*	The first change makes a copy of the cheat list, with **(edited)** in its name, in **Cheats**. The original list stays as it was, and **Update Local Cheats** doesn't change your copy
*	The cheats saved with the **Finder** (files with **(found)** in their name) are changed directly, without a copy
*	To edit it again, open the **(edited)** list. To undo everything, delete that file from `/dev_hdd0/game/ARTPS3001/USRDIR/USERLIST/` (or the USB drive's `USERLIST` folder)
*	Then enable the cheat and press **Start** as usual

Creating cheat lists (.ncl)
-----
*	NetCheat List Files are built into NetCheat PS3
*	Download and run [NetCheatPS3](http://netcheat.gamehacking.org/ncUpdater/ncUpdateDir.zip)
*	In the codes tab create a new code and name it as you wish
*	Within the textbox enter any NetCheat PS3 codes (or use the Codelist by clicking the square on the bottom left)
*	Finally click Save All and specify a save location for the new .ncl

Creating advanced cheat lists (.ncl)
-----
	New in Artemis PS3 is the ability to add option tags.
	These tags enable you to specify options for a code that has multiple effects for one address.
	Using tags instead of multiple codes condenses the overall cheats list.
	The format for an option tag is very specific and must be used exactly as described.
	A tag begin with brackets that surround an ID ([Z]).
	This ID must be a collection of capital Z's.
	For instance, a tag such as [ZZZZ] has an ID of ZZZZ. [zz] is not a valid ID.
	Following the opening tag are the elements, or options.
	Each element begins with the value that the option represents, an equal sign (=), and the name of the option.
	Elements are separated by semicolons (;).
	So right now an option tag would look something like this: [ZZ]0010=This is 0x10;0020=This is 0x20
	But now we have to end the tag. To end an option tag you simply add a forward slash (/) in front of the ID and surround 			that with brackets ([/Z]).
	Finally to actually implement this as a value for a code, simply put the ID of the tag anywhere in the code you'd like.
	For instance, in Jak 1 there are 4 different types of eco states you can be in. Red, blue, green, and yellow.
	Each uses the same line. So the appropriate code using option tags would be:
	0 201FEE08 ZZ
	0 201FEE18 FFFFFF7F
	0 201FEE0C 00000040
	[ZZ]01=Yellow;02=Red;03=Blue;04=Green[/ZZ]
