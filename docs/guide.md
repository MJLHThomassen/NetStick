# Get started with NetStick

NetStick is a USB stick that gets its files over Wi-Fi. You plug it into your embroidery machine and leave it there. New designs come from your computer or phone.

You don't need technical knowledge for this guide. You do type a few commands if you want your own server.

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
| What you install | Nothing on your computer | Docker, and a computer that is on when you want to sync |

Not sure? Start without a server. You can connect the stick to one later, and your files stay on it. In that case, go to [Put NetStick on the stick](#put-netstick-on-the-stick).

## Install the server

You can use a Windows PC, a Mac, a Raspberry Pi or a NAS. The server runs in Docker, a free program (for personal use) that runs other programs in their own box.

Do you already use Portainer or Docker? Follow the short steps in the [README](../README.md#install) and continue with [Choose your password](#choose-your-password).

### On a Windows PC or a Mac

1. Install [Docker Desktop](https://docs.docker.com/desktop/) and start it. Wait until it says that the engine is running.
2. In the settings of Docker Desktop, turn on **Start Docker Desktop when you sign in to your computer**. NetStick then starts by itself too.
3. Download [NetStick as a ZIP file](https://github.com/MJLHThomassen/NetStick/archive/refs/heads/main.zip) and unpack it. Name the folder `netstick` and put it in a place where it can stay, like your Documents.
4. Open a terminal in the folder that has the file `docker-compose.yml` in it:
   - Windows 11: right-click an empty spot in the folder and choose **Open in Terminal**.
   - Mac: open the Terminal app, type `cd` and a space, drag the folder into the window and press Enter.
5. Type this command and press Enter. The first time takes a few minutes.

   ```sh
   docker compose up -d --build
   ```

6. Type this command to see your setup code. It looks like `ABCD-EFGH`.

   ```sh
   docker compose logs netstick
   ```

If Windows asks whether Docker may use your network, allow it for private networks. Otherwise the stick can't reach the server.

### Find the address of the server

Your stick and phone need the IP address of the computer that runs the server. It looks like `192.168.1.10`.

- Windows: open **Settings**, **Network & internet**, and then the properties of your Wi-Fi or Ethernet. Look for **IPv4 address**.
- Mac: open **System Settings** and **Network**, choose your connection and then **Details**.

Put `http://` in front and `:8080` behind it, like `http://192.168.1.10:8080`. This is the address of your dashboard. Save it as a bookmark.

Your router can give the computer another address later, and then the stick can't find the server. Most routers can keep the address the same. Look for "DHCP reservation" or "static IP" in the settings of your router.

### Choose your password

Open the address of the dashboard in your browser. Enter the setup code, choose a password and click **Start**.

<img src="guide/choose-password.png" width="430" alt="The page where you enter the setup code and choose a password">

## Put NetStick on the stick

You do this once, on your computer. After that, the stick gets updates over Wi-Fi.

### With a server

1. Open the dashboard in Chrome or Edge, and choose **Sticks** and **Flash via USB**.
2. Click **Open secure page**. Browsers only allow USB on a secure page. Your browser shows a warning, because your server made its own certificate. For your own server, that's fine. Choose **Advanced** and then **Proceed** or **Continue**.
3. Choose your board in the list.
4. Hold the button on the stick while you plug it into your computer. Then let go.
5. Click **Connect**, choose **USB JTAG/serial debug unit** in the list, and wait until it's done. Don't unplug the stick while it's busy.
6. Unplug the stick and plug it in again, without holding the button.
7. Close the secure page and go back to the first page of the dashboard. Its address starts with `http://`. You need that address for the next step.

<img src="guide/flash.png" width="560" alt="The window to flash a stick via USB, with the choice of the board">

### Without a server

1. Open the [latest release](https://github.com/MJLHThomassen/NetStick/releases/latest) and download `netstick-t_dongle_s3.bin`. Don't take the file with `update` in its name.
2. Hold the button on the stick while you plug it into your computer. Then let go.
3. Open [esptool-js](https://espressif.github.io/esptool-js/) in Chrome or Edge. This is a web page of the maker of the chip.
4. Choose **Connect** and select **USB JTAG/serial debug unit**.
5. Set the flash address to `0x0`, choose the file you downloaded and choose **Program**. Wait until it's done.
6. Unplug the stick and plug it in again, without holding the button.

## Connect the stick to your Wi-Fi

Leave the stick in your computer. It only needs the power, so a USB charger works too.

1. Do you have a server? Then open **Sticks** in the dashboard, choose **Add stick** and give it a name, like "Sewing room". You now see an address and a pairing code. The code works for 15 minutes.

   <img src="guide/pairing-code.png" width="500" alt="A new stick in the dashboard, with the server address and the pairing code">

2. The screen of the stick shows a QR code. Scan it with the camera of your phone to connect to the Wi-Fi network of the stick. You can also choose the network that starts with `NetStick` in the Wi-Fi settings of your phone. It has no password.
3. The setup page opens by itself. If it doesn't, open `http://192.168.4.1` on your phone. If your phone says that this network has no internet, stay connected.
4. Choose your own Wi-Fi network and enter its password.
5. Choose **Without a server** and enter a name, or choose **With a server** and enter the address and the pairing code from the dashboard.
6. Choose **Save**. The stick restarts and connects to your Wi-Fi.

<img src="guide/stick-setup.png" width="640" alt="The setup page on a phone, without a server on the left and with a server on the right">

Your phone may stay on the network of the stick for a moment. Connect it to your own Wi-Fi again. The setup page shows the address of the stick, like `http://netstick-1a2b.local`. Save that one as a bookmark too.

The screen now shows a green block for each connection that works.

## Put designs on the stick

### With a server

1. Open **Library** in the dashboard.
2. Make a folder with **New folder**, for example "Flowers", and open it.
3. Click **Upload files**, or drag your designs into the window.
4. Click the name of your stick next to **Sticks:**. On a phone, tap the USB icon.

<img src="guide/library.png" width="760" alt="A folder with three designs in the library. The stick Sewing room is turned on for this folder">

The stick copies the files within a few seconds. Designs that you add to this folder later go to the stick by themselves. If you want everything on the stick, turn on **Mirror the whole server** under **Sticks**.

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

To update the server, download the ZIP file again. Replace everything in your `netstick` folder with the new files, and run `docker compose up -d --build` in it again. Keep the name of the folder the same, because Docker uses it to find your designs.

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
| You forgot the password of the dashboard | See [Reset your password](../README.md#reset-your-password). |
| You want to start again | Hold the button for 5 seconds. The stick forgets the Wi-Fi, the server and its name. Your files stay on it. |

You can find all colors of the light and everything the screen shows in the [README of the firmware](../firmware/README.md#screen).

Still stuck? [Open an issue on GitHub](https://github.com/MJLHThomassen/NetStick/issues) and tell us which board and machine you have.
