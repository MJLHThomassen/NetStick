# Stick firmware

Firmware for ESP32-S3 boards. The board looks like a normal USB drive to your machine. It gets its files over Wi-Fi, from your NetStick server or from its own web page.

Is this your first stick? Follow the [guide](../docs/guide.md). The [manual](../docs/manual.md#the-stick) explains how to use a stick, and what its screen and light show.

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

The easiest way is the NetStick dashboard: choose **Sticks** and **Flash via USB**. See [Flash a stick via USB](../docs/manual.md#flash-a-stick-via-usb).

You can also do it without a server. You need the file `netstick-<board>.bin`. Get it from the latest firmware release under [Releases](https://github.com/MJLHThomassen/NetStick/releases). GitHub also makes one for every change: open the latest run of the [Firmware workflow](https://github.com/MJLHThomassen/NetStick/actions/workflows/firmware.yml) and download it under **Artifacts**.

1. Hold the BOOT button while you plug the board into your PC. On the T-Dongle-S3 this is the only button.
2. Open [esptool-js](https://espressif.github.io/esptool-js/) in Chrome or Edge. Choose **Connect** and select the board.
3. Set the flash address to `0x0`, choose the `.bin` file and choose **Program**.
4. Unplug the board and plug it in again.

The stick keeps its Wi-Fi network, pairing, name and files. Don't use **Erase Flash**, because that removes the settings.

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
| `settings` | Saves settings, like the Wi-Fi password and the server address, see [Passwords](#passwords) |
| `drive` | Reads and writes the SD card or the internal flash |
| `usb_drive` | Shows the drive to the machine over USB |
| `storage` | Files on the drive, and who can use the drive: the machine or the stick |
| `network` | Wi-Fi and the setup network |
| `server_client` | Sends requests to the server |
| `github_client` | Downloads new firmware from GitHub |
| `sync` | Keeps the drive the same as the server, see [the protocol](../docs/sync-protocol.md) |
| `logs` | Keeps the last 20 lines of the log, for the Logs tab of the web page |
| `info_file` | The file `NETSTICK.TXT` with details of the stick |
| `firmware_update` | Installs new firmware, and goes back to the old one if the new one doesn't work |
| `web_page` | The web page of the stick. The page itself is in `web_page/page/` |
| `status_light` | The status light |
| `screen` | The small screen. `tools/screen_assets.py` makes its letters and icons |
| `button` | The button |

`boards/` has the settings per board. [CODE-STYLE.md](CODE-STYLE.md) explains how we write the code.

## Passwords

The stick encrypts the Wi-Fi password, its key for the server, the key for its web page and a pairing code that isn't used yet. The other settings and the files on the drive are not encrypted.

- **The key:** the chip has six small blocks of memory (eFuses) that can be written only once. The stick puts a random number in the last one, and locks it so that software can't read it. It does this once: after an update, a new flash or a factory reset it uses the same number again. If writing it fails, the stick tries one other block. It never uses more than these two. The chip makes the key for the settings from this number.
- **When:** after the first successful sync, or when the Wi-Fi works on a stick without a server. So an update that doesn't work can still go back to the old firmware with all settings. Until then, the passwords are readable in the flash.
- **If something goes wrong:** every password is first saved encrypted and checked, and only then the readable one is wiped. So the stick can lose power at any moment. Only a cut at the very moment of wiping can leave one readable password in the flash, until that piece of the flash is used again. If both blocks are in use, the stick works without encryption. If it can't read a password, it asks for the setup again. It never touches the files.
- **What it doesn't stop:** somebody who has the stick can put their own firmware on it, and let the chip decrypt the passwords. To stop that, the stick would have to refuse all other firmware, and then Flash via USB stops working too.

