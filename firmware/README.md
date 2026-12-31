# Stick firmware

Firmware for ESP32-S3 boards. The board looks like a normal USB drive to your machine. It gets its files over Wi-Fi, from your NetStick server or from its own web page.

Is this your first stick? Follow the [guide](../docs/guide.md).

## Boards

| Board | Build | Drive | State |
| --- | --- | --- | --- |
| LilyGO T-Dongle-S3 | `t_dongle_s3` | SD card, or 13 MB of internal flash without a card | Works |
| Waveshare ESP32-S3-Zero | `s3_zero` | 0.9 MB of internal flash | Not tested on a real board yet |
| Other ESP32-S3 boards with 8 MB of flash or more | `generic_8mb` | 5 MB of internal flash | Not tested on a real board yet |
| Other ESP32-S3 boards with 4 MB of flash | `generic` | 0.9 MB of internal flash | Not tested on a real board yet |

The USB plug has to be connected to the USB pins of the ESP32-S3 itself (GPIO19 and GPIO20). Does your board have an SD card slot or a status light? Set the pins under **NetStick** in `idf.py menuconfig`. A screen works if it has 160 x 80 pixels and an ST7735 chip.

SD cards have to be FAT32. Windows formats cards of 64 GB and larger as exFAT, which doesn't work.

The drive is small on boards with 4 MB, because the flash has to fit the firmware twice. That is needed for updates over Wi-Fi. Your PC shows such a drive as 2.4 MB with 0.9 MB free. The rest doesn't exist, and is marked as broken so that nothing uses it.

## Put it on a board

The easiest way is the NetStick dashboard: choose **Sticks** and **Flash via USB**. See [Flash a stick via USB](../README.md#flash-a-stick-via-usb).

You can also do it without a server. You need the file `netstick-<board>.bin`. Get it from the latest firmware release under [Releases](https://github.com/MJLHThomassen/NetStick/releases). GitHub also makes one for every change: open the latest run of the [Firmware workflow](https://github.com/MJLHThomassen/NetStick/actions/workflows/firmware.yml) and download it under **Artifacts**.

1. Hold the BOOT button while you plug the board into your PC. On the T-Dongle-S3 this is the only button.
2. Open [esptool-js](https://espressif.github.io/esptool-js/) in Chrome or Edge. Choose **Connect** and select the board.
3. Set the flash address to `0x0`, choose the `.bin` file and choose **Program**.
4. Unplug the board and plug it in again.

The stick keeps its Wi-Fi network, pairing, name and files. Don't use **Erase Flash**, because that removes the settings.

## Update over Wi-Fi

You can update a stick in the dashboard, or on the page of the stick.

- The stick looks for new firmware on GitHub when it starts, when somebody opens its page, and once a day. This also works without a server, but the stick needs internet. The page then asks if you want to update. **Not now** hides the message in that browser until there is a newer version. You can still update later: click the version in the top bar.
- It only updates after you click **Update**.
- The stick downloads the new firmware while the machine keeps using the drive.
- It restarts when the machine has not used the drive for a minute. The drive disconnects for a few seconds.
- The new firmware checks itself for 3 minutes: it has to read the drive, connect to the Wi-Fi, and reach your server or GitHub. Without a server, the drive and the Wi-Fi are enough. If this doesn't work, or if it crashes, the stick goes back to the old firmware, and its page or the dashboard shows why.
- The stick only accepts firmware that is signed with the key of this project, and never an older version.

## Set it up

You can use the stick with or without a server.

1. Do you have a server? Open **Sticks** in the dashboard, add a stick and copy the pairing code. It works for 15 minutes.
2. Connect your phone to the Wi-Fi network `NetStick-XXXX`. The setup page opens by itself. If it doesn't, open `http://192.168.4.1`.
3. Choose your Wi-Fi network. It has to be 2.4 GHz.
4. Choose **Without a server** and give the stick a name, or choose **With a server** and enter the server address and the pairing code.
5. The stick restarts and connects. Open `http://netstick-xxxx.local` to see if it worked. The setup page shows the exact address.

## The page of the stick

Open `http://netstick-xxxx.local` on a phone or computer in the same network. The first time, press the button on the stick within a minute. You only do this once on each phone or computer. Without it, everyone on your network could change the files. If you open the page from the dashboard, you don't have to press the button.

- You see all files on the stick, with a preview. For embroidery designs you can play the sewing. Pictures, sound, video, PDF files, web pages and text files have previews too, if your browser can show them.
- You can upload, rename, move and delete your own files. Files that are synced with the server can only be changed in the dashboard. **Open on Server** in the preview opens the file there.
- You can put your own files on the server, one file or a whole folder at a time. Keep the page open if you send more than one file. After that they are synced with the server.
- A change waits 6 seconds, so you can undo it. If the machine is using the drive, it waits until the machine is done. Keep the page open until then.
- After a change, the drive disconnects from the machine and connects again.
- On a stick with a screen, you choose the direction of the screen, the pages and their time under **Settings**. A preview next to it shows how the screen looks.
- With the button at the top right you choose light or dark mode, or the same as your device. The browser remembers your choice.
- Click the version in the top bar to see what is new in every version.
- You can change the Wi-Fi network and the server under **Settings**. You can also give the stick another name for its address there, like `http://sewing-room.local`.

## Without a server

Without a server, all files on the stick are your own. You put them on the stick with its page, or with a PC.

- To connect to a server later, open **Settings** on the page of the stick and choose **Connect**. Files with the same name and contents as on the server become synced, without a download.
- To disconnect, choose **Disconnect** there. All files stay on the stick and become your own files. The dashboard keeps the stick as "Disconnected", with its choice of files. If you pair it again there, files that are still the same are synced again.
- The stick gets the date and time from `pool.ntp.org`. With a server, it gets them from the server.

## How it works

- The stick stays connected to the server, so changes in the dashboard reach it within a few seconds.
- In the dashboard you can open your own files on the stick and put them on the server. The machine can keep reading the drive.
- In the dashboard you can also change the name, the `.local` address and the screen. You can only change the Wi-Fi network and the server on the page of the stick, because with a mistake there the stick can't be reached anymore.
- During an update the machine can't use the drive. The stick only starts when the machine has not used the drive for 10 seconds. Don't start an update while the machine is stitching from the drive.
- After an update the stick disconnects and connects again, so the machine reads the new files. You don't have to unplug it. On some machines you have to open the USB menu again.
- The stick never changes or removes your own files by itself. If one has the same name as a file from the server, the page of the stick asks if you want to keep both or use the file from the server.
- The stick sends the names and sizes of your own files to the server, so the dashboard can show them. It does this after an update, and 10 seconds after the machine saved something. The machine can keep reading the drive. Hidden files are left out.
- If you delete a synced file on the machine, the stick puts it back within about a minute. To remove a file for good, delete it in the dashboard.
- If you change a synced file on the machine, the stick keeps your version under a new name, like `Rose 2.pes`, before it copies a new version from the server. If your version has a different size, this also happens with the next change of another file.
- The hidden file `NETSTICK.DAT` is the list of synced files. Don't remove it.
- The stick keeps working without the server or Wi-Fi. After 20 seconds without Wi-Fi it opens its setup network, and keeps trying to connect.
- The connection to an `https://` server needs a normal certificate, like one from Let's Encrypt. Self-signed certificates don't work, and certificates from small, rarely used providers may not work either.

## Button

| Press | What it does |
| --- | --- |
| Short | Sync now, and give one phone or computer access to the page of the stick. For the next 5 minutes you can also pair the stick with another server on its web page. |
| 5 seconds | Reset the stick to factory settings. This removes the Wi-Fi network, the server, the names and the access of every phone and computer. The files on the drive are kept. After this, set up the stick again. |

## Screen

The T-Dongle-S3 has a small screen. Boards without a screen work the same.

These pages take turns, 5 seconds each. The bar at the bottom shows which page you see and how long it stays.

| Page | What you see |
| --- | --- |
| Connections | A block for the machine, the Wi-Fi and the server. Green works. Without a server there are two blocks |
| Wi-Fi | The network, the strength of the signal in dBm, and the address of the stick. Closer to 0 dBm is better |
| Server | The address of the server, and how long ago the last sync was. You don't see this page without a server |
| Free space | How much is free, and the number of files |
| Newest file | Its name, type, date and folder. The date is in GMT |
| QR code | Scan it to open the page of the stick |
| Name | The name of the stick |
| New firmware | The new version. You only see this page when there is new firmware |

If something needs your attention, a message fills the screen or takes a turn between the pages. Orange means that the stick keeps trying by itself. Red means that you may have to do something. During an update you see how many files are done. An update of the firmware shows the new version, first with the progress of the download, and then until the stick has restarted. Hold the button to see the countdown to the factory reset.

## Status light

| Light | Meaning |
| --- | --- |
| Green | Everything works |
| Green, slow blinking | There are changes, but the machine is using the drive |
| Orange | Updating the drive or the firmware. Don't unplug the stick |
| Orange, slow blinking | The server can't be reached, or the last update failed. The web page and the dashboard show why |
| Purple, slow blinking | Pairing failed, or the server did not recognize the stick. The web page shows what you can do |
| Blue, fast blinking | Connecting to Wi-Fi |
| Blue, slow blinking | The setup network is open |
| Red, slow blinking | Can't connect to the saved Wi-Fi network. The setup network is open |
| Red, slow blinking | The server never answered while pairing. Check the address |
| Red | The drive can't be read |
| White, fast blinking | You are holding the button |

## Build

You need Docker, or [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/get-started/) 6.1.

```sh
cd firmware
docker run --rm -v "$PWD:/project" -w /project espressif/idf:v6.1.1 tools/build.sh t_dongle_s3
```

This makes two files in `build-t_dongle_s3/`:

- `netstick-t_dongle_s3.bin` is for the cable.
- `netstick-t_dongle_s3-update.bin` is for updates over Wi-Fi. Don't write it to address `0x0`.

The first build downloads [esbuild](https://esbuild.github.io). It puts the scripts of the web page in one small file. The files in `components/web_page/page/` stay readable.

## Release

1. Raise `PROJECT_VER` in `CMakeLists.txt`, and write what is new in `CHANGELOG.md`.
2. Merge this to `main`. GitHub then makes the release by itself, in about 5 minutes. You can follow it under [Firmware](https://github.com/MJLHThomassen/NetStick/actions/workflows/firmware.yml). It uses the files that this workflow just built.

A merge that doesn't raise the version doesn't make a release. If a release failed, open the same page and choose **Run workflow**.

GitHub signs the firmware with the secret `FIRMWARE_SIGNING_KEY`. The sticks have the public key that belongs to it, in `components/firmware_update/firmware_update_key.h`. Keep a copy of the secret key in a safe place. Without it, every stick needs the cable to get a new key.

## Files

Every part of the stick is a folder in `components/`. The files in its `include/` folder show what the part can do, so start reading there. `main/main.c` starts all parts.

| Component | What it does |
| --- | --- |
| `settings` | Saves settings, like the Wi-Fi password and the server address |
| `drive` | Reads and writes the SD card or the internal flash |
| `usb_drive` | Shows the drive to the machine over USB |
| `storage` | Files on the drive, and who can use the drive: the machine or the stick |
| `network` | Wi-Fi and the setup network |
| `server_client` | Sends requests to the server |
| `github_client` | Downloads new firmware from GitHub |
| `sync` | Keeps the drive the same as the server, see [the protocol](../docs/sync-protocol.md) |
| `firmware_update` | Installs new firmware, and goes back to the old one if the new one doesn't work |
| `web_page` | The web page of the stick. The page itself is in `web_page/page/` |
| `status_light` | The status light |
| `screen` | The small screen. `tools/screen_assets.py` makes its letters and icons |
| `button` | The button |

`boards/` has the settings per board. [CODE-STYLE.md](CODE-STYLE.md) explains how we write the code.
