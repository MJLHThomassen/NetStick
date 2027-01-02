# What is new in the dashboard

The dashboard shows these lines on its "What's new" page. Write them for people who use the dashboard.

## 0.29.0

- In the **Logs** tab you can choose any mix of Info, Warning and Error, and a time range
- Sort the logs by time or by severity, in both directions
- Each line says if it is Info, a Warning or an Error, so you don't need the colors to see it
- New lines show up right away
- The log is sorted by time now, so the times don't jump back anymore if the clock of your computer was changed

## 0.28.0

- The **Logs** tab has everything that Docker shows now, also when the server crashes. Only the setup code stays out of it
- The downloaded log has its own name with the date and time, like `netstick-log-server-2027-01-02-1428.txt`, and its times are the same as on the page
- On an Android phone, buttons don't flash blue anymore when you tap them

## 0.27.0

- The new **Logs** tab shows what happened: changes in the library, sticks that go online or offline, syncing, sign-ins and errors. You can search in it, show only the problems, and download it. Docker shows the same lines

## 0.26.0

- On a phone, the embroidery viewer has everything that it has on a computer: a + where the needle is, and buttons to go one stitch back or forward and to zoom

## 0.25.0

- Sort your files and folders by name, date or size. The arrow turns the order around
- With icons and large pictures, files now have the USB icon too, to choose which sticks they are on
- You can take one file off a stick if the rest of its folder is on it
- "What's new" doesn't show stars around words anymore

## 0.24.0

- **Flash via USB** can put your Wi-Fi on a new stick, so you don't need your phone. If the server is installed on the same computer, you can choose the network from a list
- **Manually install firmware** is a third choice there, with the file and the steps to do it yourself
- After flashing, you see the exact name of the stick's own Wi-Fi network, and what to do if the setup page doesn't open

## 0.23.0

- "Recently deleted" is now called "Trash", and you can empty it with "Empty Trash"
- On a computer, the page of a folder has more room for your files. The buttons for the list, icons and large view are next to the sticks

## 0.22.0

- **Flash via USB** can set up a new stick. You only enter your Wi-Fi on the stick, and then it connects to your server by itself, with an encrypted connection
- You can copy the pairing code and the address of the server with a button
- With Docker, the address for a new stick starts with `https://`

## 0.21.1

- Every version of the server also comes as a ready-made Docker image, for normal PCs and for ARM computers like a Raspberry Pi

## 0.21.0

- Pairing codes have 12 letters now, so nobody can guess them. To pair a stick, it needs firmware 0.13.0 or newer. Sticks that are already paired keep working
- You can pair a stick with the `https://` address of your server too

## 0.20.1

- With Docker, the Settings window links to the manual, which explains how to change the folder
- The Settings window explains that the folder is the data storage of NetStick, and not a folder with your uploaded files

## 0.20.0

- There is a Settings window in the Account menu. It shows the folder with your files, and you can choose another one there
- With Docker, set the folder with `NETSTICK_FOLDER`

## 0.19.0

- There are installers for Windows, Mac and Linux, so you don't need Docker anymore
- In Windows, NetStick has an icon next to the clock. You can open and stop NetStick there
- After you install NetStick, you only have to choose a password. You don't need a setup code

## 0.18.0

- The server uses port 7842, and 7843 for https, because other programs often use the old ports. Open the dashboard on the new port and pair your sticks again
- Sticks get the certificate of the server when you pair them. From then on, their connection is encrypted. This needs firmware 0.12.0
- The Library and the Sticks tab show when there is new firmware for your sticks
- The firmware has its own "What's new" page. There is a link to it on the page of the server

## 0.17.1

- On the secure page, the dashboard shows the right server address when you add a stick

## 0.17.0

- Sticks download new firmware from GitHub themselves, so a stick needs internet for an update
- A mock stick can also update its firmware without a server. Download the mock stick again for this

## 0.16.0

- Put the newest firmware on a stick with the USB plug, right from the Sticks page. This works on a computer in Chrome, Edge and Firefox
- The dashboard also has a secure address, on port 8443. Browsers need it to use USB

## 0.15.1

- You can disconnect a mock stick from the server on its own page, and use it without a server. Download the mock stick again for this

## 0.15.0

- The library and the sticks are easier to use on a phone
- You can zoom in on a design, and go one stitch back or forward
- A design is shown on cotton, and you can choose another background color
- Use "Open stick" to go to the page of a stick
- The top bar has a link to NetStick on GitHub
- You can see what is new after an update, or by clicking the version in the top bar

## 0.14.1

- A mock stick can show how a firmware update works

## 0.14.0

- Light and dark mode can follow your phone or computer
- A stick can look for new firmware by itself

## 0.13.0

- A file opens in a window that fits on the screen, or on its own page on a phone
- You can edit text files
- Embroidery files can show how they are stitched
- The top bar has a button for light and dark mode
- The page of a stick can open a file in the dashboard

## 0.12.0

- New firmware shows up within 2 minutes while the dashboard is open

## 0.11.1

- The window of the mock stick has no scroll bar, and opens the page in your own browser

## 0.11.0

- The mock stick has its own page and a window with the screen

## 0.10.0

- Code that was not used anymore is gone

## 0.9.0

- You can download a mock stick, to try NetStick without a real one

## 0.8.0

- You can download the newest firmware to install it via USB

## 0.7.0

- You can open the page of a stick without pressing its button
- You can update the firmware of a stick over Wi-Fi

## 0.6.0

- You can open files that are only on a stick, and put them in the library
- You can change the address and the screen of a stick

## 0.5.0

- More files have a preview, like pictures, text, sound and video
- You can see the storage space of the server
- The library has three views: a list, icons and large pictures
- "Recently deleted" has its own page

## 0.4.0

- The dashboard has a new look

## 0.3.0

- You can see how far a sync is
- You can leave files out while a stick mirrors the whole server

## 0.2.0

- Every page shows the version

## 0.1.0

- The first version, with a library, sticks and previews of embroidery files
