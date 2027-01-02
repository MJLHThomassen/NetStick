# What is new in the firmware

The dashboard shows these lines when a new version is ready. Write them for people who use a stick.

## 0.20.1

- The tiles on the page of the stick are thinner, so there is more room for your files

## 0.20.0

- New lines in the Logs tab show up right away
- You can show or hide info, warnings and errors in the Logs tab, and choose a time range
- You can sort the log by time or severity
- Every line in the log says if it is info, a warning or an error

## 0.19.3

- The code is shorter and easier to read. Nothing changes in how the stick works

## 0.19.2

- The Wi-Fi radio of the stick stays on all the time. This should help if the stick often loses the Wi-Fi
- The log says why the stick lost the Wi-Fi, and how strong the signal is
- The log says more clearly if there is new firmware
- A downloaded log has the name of the stick, the date and the time in its file name
- A downloaded log also has everything that the stick wrote to its serial port since the start

## 0.19.1

- The page of the stick does not flash blue anymore when you tap a button on an Android phone

## 0.19.0

- The page of the stick has a Logs tab. It shows the last 20 things that happened, also from just before a crash or restart. They are gone when you unplug the stick
- On a phone, the tabs, the version, and light or dark mode are in a menu at the top right

## 0.18.0

- The embroidery viewer on the page of the stick is now the same as in the dashboard. You can zoom in, go one stitch back or forward and choose the background, and a + shows where the needle is
- You see all thread colours of a design, and how many stitches it has

## 0.17.0

- The stick encrypts your Wi-Fi password and its keys, so nobody can read them from a copy of its memory. This happens by itself after the update
- The key for this is made once and stays in the chip for good. If you go back to older firmware, set up the Wi-Fi and the server again. Your files stay
- A tap on the play button of a design no longer closes the file on a phone

## 0.16.0

- The drive has a file `NETSTICK.TXT`, which you can open on a PC. It shows the firmware version, the address and other details of the stick
- You can sort the files on the page of the stick by name, date or size
- A file from the server gets the date when it last changed there. Files that are already on the stick get it when they change

## 0.15.0

- The dashboard can also put your Wi-Fi on a new stick, so you don't need your phone to set it up
- When your phone is connected to the stick, the screen shows a second QR code that opens the setup page. Not every phone opens that page by itself

## 0.14.0

- The dashboard can set up a new stick when it puts the firmware on it. The stick then connects to your server by itself, with an encrypted connection
- The stick uses exactly the address of the server that you enter. With `https://` the connection is encrypted, and with `http://` it isn't
- The page and the screen show the address that the stick really uses

## 0.13.0

- You can enter the address of your server with or without `http://` or `https://`. The stick uses an encrypted connection if the server has one
- The page of the stick shows if the connection with your server is encrypted
- The pairing code never leaves the stick anymore. The stick uses it to check that it is talking to your own server

## 0.12.0

- The connection between the stick and your own server is encrypted. This starts when you pair the stick, so pair it again if you already use it

## 0.11.1

- There is now firmware for boards with 4 MB of flash too, like the Waveshare ESP32-S3-Zero

## 0.11.0

- The stick gets new firmware from GitHub, so it also updates without a server

## 0.10.1

- Fix: a browser without access could not open the page of the stick, also not for the first setup

## 0.10.0

- You can use the stick without a server, and connect it to one later
- You can disconnect the stick from its server. All files stay on the stick, and you can change them there
- The version is in the top bar of the page. Click it to see what is new in every version
- The buttons under "Settings" are easier to use on a phone
- The stick has a new icon

## 0.9.6

- The stick looks for new firmware by itself, and its page asks if you want to update
- The screen shows when there is new firmware
- Light and dark mode can follow your phone or computer
- Messages are at the top of the page

## 0.9.5

- The page of the stick has a button for light and dark mode
- The preview of a file always uses the full height, and has buttons to rename, move and delete the file
- "Open on Server" opens the file in the dashboard
- Every file in the list has a download button
- The screen shows the download of new firmware, and when it waits until the drive is not used

## 0.9.4

- The Wi-Fi icon on the screen shows how strong the signal is
- The screen shows the same free space as the dashboard
- The page of the stick shows the number of thread colours on one line, and no sewing time
- The page of the stick calls the machine "USB Host"

## 0.9.3

- The page of the stick shows the right number of files during an update

## 0.9.2

- If the server gives an error, the stick tries again within a few minutes instead of an hour

## 0.9.0

- Update the stick from the dashboard, without a cable
- Open the page of the stick from the dashboard, without pressing the button
- Boards with 8 MB of flash have their own version
