# Get started with NetStick

NetStick is a USB stick that gets its files over Wi-Fi. You plug it into your embroidery machine and leave it there. New designs come from your computer or phone.

You don't need technical knowledge for this.

1. [What you need](#what-you-need)
2. [Install the server](#install-the-server) (you can skip this)
3. [Put NetStick on the stick](#put-netstick-on-the-stick)
4. [Connect the stick to your Wi-Fi](#connect-the-stick-to-your-wi-fi)
5. [Put designs on the stick](#put-designs-on-the-stick)
6. [Use it on your machine](#use-it-on-your-machine)
7. [If something doesn't work](#if-something-doesnt-work)

## What you need

- A **LilyGO T-Dongle-S3**. This is a small USB stick with a screen and Wi-Fi. NetStick also has firmware for [other boards](../firmware/README.md#boards), but nobody has tested those on a real board yet.
- A **microSD card**, if you want more space. Without a card you have 13 MB, which is enough for many designs. The card has to be FAT32. Most cards of 32 GB or less already are. Put the card in before you start. The slot is hidden in the USB plug of the stick.
- A **computer** with Chrome or Edge.
- A **phone**, for the setup.
- **Wi-Fi** of 2.4 GHz near your machine. Almost every router has this. The stick can't use 5 GHz.

The stick works as a normal USB drive, so your machine has to be able to read designs from a USB stick. We tried it on a Bernette 79b and a Brother Stellaire XJ1.

### With or without a server?

The server is a program on a computer in your home. It keeps all your designs in one place and sends them to your sticks.

| | Without a server | With a server |
| --- | --- | --- |
| Good for | One stick | More sticks, or a large collection |
| Where you add designs | On the web page of the stick | In the dashboard, a web page of the server |
| When you can add designs | When the stick is on | Always. The stick gets them when it's on |
| What you install | Nothing | NetStick, on a computer that is on when you want to sync |

Not sure? Start without a server. You can connect the stick to one later, and your files stay on it. In that case, go to [Put NetStick on the stick](#put-netstick-on-the-stick).

## Install the server

Use a computer that is on when you use your machine.

1. Open the [releases of the server](https://github.com/MJLHThomassen/NetStick/releases?q=%22NetStick+server%22&expanded=true) and download the newest installer for your computer:

   | Computer | File |
   | --- | --- |
   | Windows 10 or 11 | `NetStick-Windows.exe` |
   | Mac with macOS 13.5 or later | `NetStick-Mac.pkg` |
   | Ubuntu, Debian or Linux Mint | `netstick-linux-amd64.deb` |
   | Raspberry Pi with the 64-bit system | `netstick-linux-arm64.deb` |

2. Open the file. The installer is not signed, so your computer warns you the first time:
   - Windows: click **More info** and then **Run anyway**.
   - Mac: close the message. Open **System Settings** and **Privacy & Security**, and click **Open Anyway**.
3. Follow the steps of the installer. On Linux, open NetStick from your apps when it's done.
4. The dashboard opens in your browser. This is the web page where you manage your designs and sticks. Choose a password and click **Start**.

<img src="guide/choose-password.png" width="430" alt="The page where you choose a password for the dashboard">

NetStick starts together with your computer. To open the dashboard later, open NetStick from the Start menu or your apps. In Windows, you can also click its icon next to the clock.

Do you have a NAS, or do you prefer Docker? Follow [Docker](../README.md#docker) or [Docker Compose](../README.md#docker-compose) in the README.

### Find the address of the server

Your stick and phone need the IP address of the computer with the server. It looks like `192.168.1.10`.

- Windows: open **Settings**, **Network & internet**, and then the properties of your Wi-Fi or Ethernet. Look for **IPv4 address**.
- Mac: open **System Settings** and **Network**, choose your connection and then **Details**.

Put `http://` in front and `:7842` behind it, like `http://192.168.1.10:7842`. If the address bar of your dashboard shows another number than `7842`, use that one. Write this address down. With it, you can also open the dashboard on your phone or another computer at home.

Your router can give the computer another address later, and then the stick can't find the server. Most routers can keep the address the same. Look for "DHCP reservation" or "static IP" in the settings of your router.

## Put NetStick on the stick

You do this once, on your computer. After that, the stick gets updates over Wi-Fi.

### With a server

1. Open the dashboard in Chrome or Edge, on the computer where you installed the server. Choose **Sticks** and **Flash via USB**.
2. Keep **Set up a new stick** selected and choose your board in the list.
3. Enter a name for the stick, like "Sewing room". The address of the server is filled in. If it's empty, enter `https://`, [the IP address of your server](#find-the-address-of-the-server) and `:7843`, like `https://192.168.1.10:7843`.
4. Choose your Wi-Fi, or type its name, and enter the password. It has to be a 2.4 GHz network. You can also leave it empty and do this later with your phone.
5. Hold the button on the stick while you plug it into your computer. Then let go.
6. Click **Connect**, choose **USB JTAG/serial debug unit** in the list, and wait until it's done. Don't unplug the stick while it's busy.
7. Unplug the stick and plug it in again, without holding the button.

On another computer, the dashboard first asks you to open a secure page. Your browser shows a warning there, because your server made its own certificate. For your own server, that's fine. Choose **Advanced** and then **Proceed** or **Continue**.

<img src="guide/flash.png" width="560" alt="The window to flash a stick via USB, with the name of the new stick, the address of the server and the Wi-Fi">

### Without a server

1. Open the [latest release](https://github.com/MJLHThomassen/NetStick/releases/latest) and download `netstick-t_dongle_s3.bin`. Don't take the file with `update` in its name.
2. Hold the button on the stick while you plug it into your computer. Then let go.
3. Open [esptool-js](https://espressif.github.io/esptool-js/) in Chrome or Edge. This is a web page of the maker of the chip.
4. Choose **Connect** and select **USB JTAG/serial debug unit**.
5. Set the flash address to `0x0`, choose the file you downloaded and choose **Program**. Wait until it's done.
6. Unplug the stick and plug it in again, without holding the button.

## Connect the stick to your Wi-Fi

Did you already enter your Wi-Fi in the dashboard? Then you can skip this part. If the stick can't connect, it makes its own Wi-Fi network again, and you can do these steps after all.

Leave the stick in your computer. It only needs the power, so a USB charger works too.

1. The screen of the stick shows a QR code. Scan it with the camera of your phone to connect to the Wi-Fi network of the stick. You can also choose the network that starts with `NetStick` in the Wi-Fi settings of your phone. It has no password.
2. The setup page opens by itself on most phones. If it doesn't, scan the second QR code on the screen of the stick, or open `http://192.168.4.1` on your phone. If your phone says that this network has no internet, stay connected.
3. Choose your own Wi-Fi network and enter its password.
4. Do you see **Your server**? Then the stick already knows your server, and you don't have to do anything here. Otherwise, choose **Without a server** and enter a name.
5. Choose **Save**. The stick restarts and connects to your Wi-Fi.

<img src="guide/stick-setup.png" width="640" alt="The setup page on a phone, without a server on the left and with a server that the stick already knows on the right">

Did you put NetStick on the stick without the dashboard, and do you have a server? Then [connect it with a pairing code](#connect-to-a-server-with-a-pairing-code).

Your phone may stay on the network of the stick for a moment. Connect it to your own Wi-Fi again. The setup page shows the address of the stick, like `http://netstick-1a2b.local`. Save it as a bookmark.

The screen now shows a green block for each connection that works.

### Connect to a server with a pairing code

You only need this for a stick that doesn't know your server yet.

1. Open **Sticks** in the dashboard, choose **Add stick** and give it a name. You now see an address and a pairing code. The code works for 15 minutes. If the address has `localhost` in it, use [the IP address of your server](#find-the-address-of-the-server) instead of that word.

   <img src="guide/pairing-code.png" width="500" alt="A new stick in the dashboard, with the server address and the pairing code">

2. On the setup page of the stick, choose **With a server** and enter the address and the code. Is the stick already on your Wi-Fi? Then open its page, and choose **Connect** under **Settings**.

## Put designs on the stick

### With a server

1. Open **Library** in the dashboard.
2. Make a folder with **New folder**, for example "Flowers", and open it.
3. Click **Upload files**, or drag your designs into the window.
4. Click the name of your stick next to **Sticks:**. On a phone, tap the USB icon.

<img src="guide/library.png" width="760" alt="A folder with three designs in the library. The stick Sewing room is turned on for this folder">

The stick copies the files within a few seconds. Designs that you add to this folder later go to the stick by themselves. If you want everything on the stick, turn on **Mirror the whole server** under **Sticks**.

Always use the dashboard to add or download designs. The folder in **Settings** is the data storage of NetStick. Your designs are in there, but not under their own names, and designs that you put in there yourself don't show up.

To remove a design from the stick, click the name of the stick again or delete the design in the library. Deleted files stay in **Recently deleted** for 30 days.

### Without a server

1. Open the address of the stick on your phone or computer. You have to be on the same Wi-Fi network.
2. The first time, the page asks you to press the button on the stick. Press it briefly.
3. Choose **Upload files** and select your designs.

<img src="guide/stick-page.png" width="320" alt="The page of the stick on a phone, with folders and designs">

A change waits 6 seconds, so you can still undo it. Keep the page open until the change is saved.

## Use it on your machine

1. Plug the stick into the USB port of your machine and turn on the machine.
2. Open the USB menu on your machine, like you do with any USB stick, and choose a design.

The stick gets its power from the machine. New designs arrive when the machine is on and the stick has Wi-Fi. The designs are stored on the stick itself, so you can use them without Wi-Fi and when the server is off.

- When there are new designs, the stick disconnects from the machine for a moment and comes back. On some machines you have to open the USB menu again to see them.
- Don't add or change designs while the machine is stitching from the stick. The stick waits until the machine hasn't used it for 10 seconds, but it can't see if the machine still needs the design.
- Don't unplug the stick while its light is orange.

Does your machine only read designs from a certain folder? In the dashboard, open **Sticks** and change **Folder on the stick**. Without a server, make that folder on the page of the stick.

### Updates

The dashboard or the page of the stick tells you when there is new firmware. Choose **Update** and leave the stick plugged in. Your files and settings stay on the stick.

To update the server, download the newest installer and run it. Your designs, sticks and password stay.

## If something doesn't work

| What you see | What you can do |
| --- | --- |
| The list is empty when you click **Connect** | Unplug the stick, hold the button, plug it in while you hold it, and try again. |
| You can't choose **Flash via USB**, or the window says that the browser can't use USB | Use Chrome or Edge on a computer. The server also needs internet to find the firmware. |
| Your Wi-Fi network is not in the list | The stick only sees 2.4 GHz. Check if that is turned on in your router, and bring the stick closer to it. |
| The light blinks red slowly | The stick can't connect. Check the Wi-Fi password, or the address of the server. Connect your phone to the network of the stick again. The page there shows what went wrong. |
| The light blinks purple slowly | The pairing didn't work. The code may be too old. Get a new one in the dashboard. Then press the button on the stick, open the page of the stick and enter the new code. |
| The light blinks orange slowly | The stick can't reach the server, or the last update failed. The page of the stick shows which one. Check if the computer with the server is on and if its address is still the same. |
| The address with `.local` doesn't open | Press the button on the stick and scan the QR code on its screen. Your phone has to be on the same Wi-Fi network. |
| The screen is red and says "FAT32?" | The stick can't read the SD card. Copy your files from the card if you need them, and format the card as FAT32 on a computer. Formatting erases the card. |
| The machine doesn't see new designs | Close the USB menu and open it again. If that doesn't help, check if the machine can read this type of design. |
| Windows blocks the installer and there is no **Run anyway** | Smart App Control is on. It blocks every program that isn't signed. Use the stick without a server, or install the server on another computer. |
| You forgot the password of the dashboard | See [Reset your password](manual.md#reset-your-password). |
| You want to start again | Hold the button for 5 seconds. The stick forgets the Wi-Fi, the server and its name. Your files stay on it. |

The [manual](manual.md) explains all features, all colors of the light and everything the screen shows.

Still stuck? [Open an issue on GitHub](https://github.com/MJLHThomassen/NetStick/issues) and tell us which board and machine you have.
