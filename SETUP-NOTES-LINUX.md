# Studio 1824c + Ableton Live 11 on Linux: setup notes

How one machine was set up, start to finish, with only the steps that worked.
Result: the full 18-in/18-out interface, a working mixer window, and Ableton
Live 11 Suite running at **48 kHz with a 128-sample buffer and no missed audio
deadlines** in the tests at the end.

| Component | Version used (December 2026) |
|---|---|
| Interface | PreSonus Studio 1824c, USB `194f:010d`, firmware 3.11 |
| OS | Ubuntu 26.04.1 LTS, kernel 7.0.0-48-generic, GNOME |
| Audio | PipeWire 1.6.2 with `pipewire-jack` |
| Wine | WineHQ stable 11.0, with the kernel's `ntsync` driver |
| ASIO driver | WineASIO 1.3.0, one line changed |
| DAW | Ableton Live 11 Suite 11.3.43 (64-bit) |

These steps were worked out on Ubuntu's Wine 10 and then moved to Wine 11. They
are written here in the order to use on a fresh machine, going straight to
Wine 11. That exact order has not been replayed from an empty install.

Contents: [1 Interface](#1-the-interface) ·
[2 Mixer](#2-the-mixer) ·
[3 PipeWire](#3-pipewire-all-18-channels) ·
[4 Real-time priority](#4-real-time-priority) ·
[5 Wine 11](#5-wine-11-and-ntsync) ·
[6 Live](#6-ableton-live) ·
[7 WineASIO](#7-wineasio) ·
[8 Launcher](#8-launcher) ·
[9 First start](#9-first-start) ·
[10 Checks](#10-check-it) ·
[11 Measurements](#11-measurements) ·
[12 Overnight updates](#12-run-updates-overnight)

## 1. The interface

The 1824c needs no driver: the kernel's USB audio driver handles it.

**A red power button means there is no USB connection**, not necessarily a
firmware or hardware fault. Here it was a USB cable that carried power but no
data. With a good cable the button turns blue and the interface appears:

```sh
lsusb | grep 194f          # 194f:010d PreSonus Audio Electronics, Inc. Studio 1824c
cat /proc/asound/cards     # S1824c
```

## 2. The mixer

From a checkout of this repository:

```sh
sudo apt install python3-gi gir1.2-gtk-3.0 gir1.2-webkit2-4.1
sudo install -m644 99-presonus-1810c.rules /etc/udev/rules.d/
sudo udevadm control --reload && sudo udevadm trigger --action=add --subsystem-match=usb
/usr/bin/python3 ucapp.py
```

The udev rule covers the 1824c as well as the 1810c. The window should show
"Studio 1824c" and 9 output pairs.

For an icon in the applications menu, run this from the checkout:

```sh
mkdir -p ~/.local/share/applications
cat > ~/.local/share/applications/studio-1824c-mixer.desktop <<EOF
[Desktop Entry]
Type=Application
Name=Studio 1824c Mixer
Exec=/usr/bin/python3 "$PWD/ucapp.py"
Icon=$PWD/packaging/studio-1810c.svg
Terminal=false
Categories=AudioVideo;Audio;Mixer;
StartupWMClass=studio-1810c
EOF
```

`StartupWMClass` is `studio-1810c` on purpose: that is the name the window
reports, and it keeps the window grouped with its icon in the dock. Right-click
the running app in the dock to pin it.

Use this mixer for direct monitoring while recording. The signal then stays
inside the interface, so Live's buffer size does not affect what you hear.

## 3. PipeWire: all 18 channels

By default PipeWire opened the 1824c as 8-channel surround at 176.4 kHz. The
**Pro Audio** profile gives all 18 inputs and 18 outputs at 48 kHz:

```sh
CARD=$(pactl list short cards | awk '/Studio_1824c/{print $2}')
pactl set-card-profile "$CARD" pro-audio
pactl list short sinks   | grep 1824c    # s32le 18ch 48000Hz
pactl list short sources | grep 1824c
```

Optionally make it the default output:

```sh
pactl set-default-sink "$(pactl list short sinks | awk '/Studio_1824c/{print $2}')"
```

Both settings were still in place after a reboot.

## 4. Real-time priority

This made the largest difference to dropouts. Without it, Live's audio threads
compete with every other program on the computer.

Ubuntu's PipeWire package already ships suitable limits for the `pipewire` group
in `/etc/security/limits.d/25-pw-rlimits.conf` (real-time priority up to 95).
Your user only has to join the group:

```sh
sudo usermod -aG pipewire "$USER"
```

**Reboot afterwards.** Logging out was not enough here, because the systemd user
manager that starts PipeWire kept running with the old permissions. Then check:

```sh
ulimit -r      # 95
```

## 5. Wine 11 and ntsync

Live coordinates about 30 audio threads. Wine 11 can do that through the
kernel's `ntsync` driver, which cut Live's CPU use to roughly a fifth to less
than a half of what Wine 10 needed, depending on the buffer size.

If Ubuntu's own Wine is installed, remove it first:

```sh
sudo apt remove wine wine64 libwine wine64-tools libwine-dev
```

Add WineHQ's repository. Change `resolute` if you are on another Ubuntu release.
The key has to be converted to binary form, as shown, or apt on 26.04 ignores it:

```sh
sudo dpkg --add-architecture i386
sudo mkdir -pm755 /etc/apt/keyrings
curl -fsSL https://dl.winehq.org/wine-builds/winehq.key \
  | sudo gpg --dearmor --yes -o /etc/apt/keyrings/winehq-archive.key
sudo curl -fsSLo /etc/apt/sources.list.d/winehq-resolute.sources \
  https://dl.winehq.org/wine-builds/ubuntu/dists/resolute/winehq-resolute.sources
sudo apt update
sudo apt install --install-recommends winehq-stable wine-stable-dev
```

Load `ntsync` now and at every boot:

```sh
echo ntsync | sudo tee /etc/modules-load.d/ntsync.conf
sudo modprobe ntsync
ls -l /dev/ntsync          # should exist and be readable and writable by everyone
```

## 6. Ableton Live

Live was copied from an existing, licensed Windows installation on another
drive, not installed with the Windows installer. Mount that drive read-only and
set `WIN` to its mount point and `WINUSER` to the Windows user name.

```sh
WIN="/path/to/windows/drive"
WINUSER="your-windows-user"
export WINEPREFIX="$HOME/.wine-ableton" WINEARCH=win64 WINEDEBUG=-all
V="Live 11.3.43"           # the version folder in your own AppData

# create the Wine environment and present it as Windows 10
WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -i
wineserver -w
wine winecfg /v win10

# the program
mkdir -p "$WINEPREFIX/drive_c/ProgramData/Ableton"
rsync -a "$WIN/ProgramData/Ableton/Live 11 Suite" "$WINEPREFIX/drive_c/ProgramData/Ableton/"

# the Visual C++ runtime that ships with Live
wine "$WINEPREFIX/drive_c/ProgramData/Ableton/Live 11 Suite/Redist/vcredist.exe" /install /quiet /norestart

# preferences
P="$WINEPREFIX/drive_c/users/$USER/AppData/Roaming/Ableton/$V/Preferences"
mkdir -p "$P"
cp "$WIN/Users/$WINUSER/AppData/Roaming/Ableton/$V/Preferences/"{Preferences,Library}.cfg "$P/"

# packs and User Library (Wine's Documents folder is your own ~/Documents)
mkdir -p ~/Documents/Ableton
rsync -a "$WIN/Users/$WINUSER/Documents/Ableton/" ~/Documents/Ableton/
```

`Library.cfg` stores the library's Windows path. It worked unchanged here because
the Windows and Linux user names are the same. If yours differ, set the library
location again in Live's preferences.

**Authorization.** Live sees Wine as a new computer, so it needs one of your
authorizations even on the same hardware. If none are left, Ableton support can
grant another. Use the offline method: copy the hardware code from Live into your
Ableton account, download the `.auz` file, and open it with Live:

```sh
cd "$WINEPREFIX/drive_c/ProgramData/Ableton/Live 11 Suite/Program"
wine "Ableton Live 11 Suite.exe" "$(winepath -w ~/Downloads/Authorize_XXXX.auz)"
```

## 7. WineASIO

WineASIO connects Live to PipeWire through its JACK interface.

```sh
sudo apt install build-essential git libjack-jackd2-dev pipewire-jack
mkdir -p ~/.local/src
git clone https://github.com/wineasio/wineasio.git ~/.local/src/wineasio
cd ~/.local/src/wineasio
git checkout v1.3.0
git submodule update --init
```

**Remove the memory lock.** WineASIO locks all of the program's future memory
into RAM. Under an ordinary memory-lock limit every later allocation fails, and
Live freezes or crashes as soon as WineASIO is selected:

```sh
sed -i 's|^\( *\)mlockall(MCL_FUTURE);|\1/* mlockall(MCL_FUTURE); */|' asio.c
grep -n mlockall asio.c     # should show the line commented out
cd -
```

Set 18 inputs and 18 outputs:

```sh
export WINEPREFIX="$HOME/.wine-ableton" WINEDEBUG=-all
K='HKCU\Software\Wine\WineASIO'
wine reg add "$K" /v "Number of inputs"     /t REG_DWORD /d 18  /f
wine reg add "$K" /v "Number of outputs"    /t REG_DWORD /d 18  /f
wine reg add "$K" /v "Connect to hardware"  /t REG_DWORD /d 1   /f
wine reg add "$K" /v "Autostart server"     /t REG_DWORD /d 0   /f
wine reg add "$K" /v "Fixed buffersize"     /t REG_DWORD /d 0   /f
wine reg add "$K" /v "Preferred buffersize" /t REG_DWORD /d 128 /f
```

**Build and install it with `wineasio-keeper`.** The script keeps WineASIO in your
home folder (`~/.local/lib/wineasio`), so it needs no administrator rights. Wine finds
it there through `WINEDLLPATH`. From the checkout of this repository:

```sh
mkdir -p ~/.local/bin ~/.local/share/wineasio-keeper
install -m755 extras/ableton-live/wineasio-keeper ~/.local/bin/
install -m644 extras/ableton-live/asio_check.c ~/.local/share/wineasio-keeper/
~/.local/bin/wineasio-keeper
```

The last line of its output should start with `now using`. The launcher in step 8 runs
the script before every start of Live:

- If nothing changed, it returns at once.
- If Wine was updated or a driver file is damaged, it rebuilds WineASIO from
  `~/.local/src/wineasio` without downloading anything. It then opens the new driver as
  a test, and only switches to it if that works.
- If the rebuild fails, it keeps the previous version when that still works, and shows a
  notification either way.

It writes a log to `~/.local/lib/wineasio/keeper.log`. A future major version of Wine
may need a newer WineASIO, which the script cannot fetch.

If you installed WineASIO into Wine's own folder before, delete those files. Wine
prefers them over the copy in your home folder:

```sh
sudo rm -f /opt/wine-stable/lib/wine/x86_64-*/wineasio*
```

## 8. Launcher

Two more scripts from [`extras/ableton-live`](extras/ableton-live):

- **`ableton-live`** starts Live with the right buffer size, driver folder and helpers.
  WineASIO's own setting decides Live's buffer, not `pw-jack -p`, so it sets both.
- **`live-rt`** gives Live's audio threads real-time priority, because Wine did not do
  that by itself.

```sh
install -m755 extras/ableton-live/ableton-live extras/ableton-live/live-rt ~/.local/bin/
```

Menu entry:

```sh
mkdir -p ~/.local/share/applications
cat > ~/.local/share/applications/ableton-live-11.desktop <<EOF
[Desktop Entry]
Type=Application
Name=Ableton Live 11 Suite
Exec=$HOME/.local/bin/ableton-live
Icon=$HOME/.wine-ableton/drive_c/ProgramData/Ableton/Live 11 Suite/Resources/Icons/live_suite.ico
Categories=AudioVideo;Audio;
StartupWMClass=ableton live 11 suite.exe
EOF
```

Use a different buffer for one session with, for example,
`LIVE_BUFFER=256 ableton-live`.

## 9. First start

1. Start Live from the menu entry.
2. Open **Options → Preferences → Audio**. Set **Driver Type** to **ASIO** and
   **Audio Device** to **WineASIO**. Under Wine a menu choice sometimes only
   registers the second time.
3. Enable the channels you need under **Input Config** and **Output Config**.
   Channels 1-18 follow the interface's own order; outputs 1/2 are the main pair.
4. Quit Live normally once, so that it saves the audio device.

## 10. Check it

With Live running:

```sh
# Live's main process
P=$(for p in $(pgrep -f "Live 11 Suite.exe"); do
      [ "$(cat /proc/$p/comm)" = MainThread ] && echo $p; done | head -1)

grep -i "realtime priority" /proc/$P/limits                   # 95
grep -o "/.*wineasio.*" /proc/$P/maps | sort -u               # ~/.local/lib/wineasio/...
ls -l /proc/$P/fd | grep -c ntsync                            # more than 0 (about 70 here)
ps -L -o cls=,rtprio=,comm= -p $P | sort | uniq -c            # AudioCalc: FF 70, data-loop.0: FF
pw-link -l | grep -A1 "Ableton Live 11 Suite:out_1$"          # linked to the 1824c
pw-top                                                        # ERR for Live should stay still
```

Live's log, `Preferences/Log.txt` in the folder from step 6, reports the buffer
size and latency it opened.

## 11. Measurements

Method: a cable from line output 2 to front input 1. A small JACK client played a
steady tone through it and flagged every discontinuity in the recording, while
PipeWire's error counters recorded missed deadlines. Live played dense six-note
chords on Wavetable tracks throughout. Each buffer size was forced for the whole
audio graph with `pw-metadata -n settings 0 clock.force-quantum N` and released
with `0` afterwards.

Live's missed deadlines in 60 seconds, 8 Wavetable tracks, 48 kHz:

| Buffer | Wine 10 | Wine 11 + ntsync | + real-time priority |
|---|---|---|---|
| 512 | 9 | 3 | **0** |
| 256 | 94 | 21 | **0** |
| 128 | 512 | 206 | **0** |
| 64 | 3187 | 1210 | not tested |

With 16 tracks and real-time priority: **0** at 128 and at 256 (3 minutes each),
and 0 at 64 (1 minute). Live used about 127% CPU at 128 and 257% at 64, where
100% is one core of a 16-thread machine.

Sample rate, interface only, with Live closed: 48 kHz was the cleanest. 96 kHz
missed deadlines at every buffer size, before real-time priority was set up.

**Open question:** the loopback recording still showed an occasional click with
no missed deadline, at several buffer sizes, and once with Live closed. The cause
is not known. These were short tests on one machine, so test your own setup
before recording anything important.

## 12. Run updates overnight

Background updates can get in the way of a recording. One snap update ran in the same
minute as a burst of clicks in the tests above. That does not prove it caused them, but
updates are easy to move. These settings suit a computer that stays on overnight.

Snap packages, between 3:00 and 4:00:

```sh
sudo snap set system refresh.timer=03:00-04:00
snap refresh --time
```

Ubuntu packages, with the check at 3:00 and the installation at 3:30:

```sh
for x in "apt-daily 03:00" "apt-daily-upgrade 03:30"; do
  set -- $x
  sudo mkdir -p /etc/systemd/system/$1.timer.d
  printf '[Timer]\nOnCalendar=\nOnCalendar=*-*-* %s\nRandomizedDelaySec=0\nPersistent=false\n' "$2" \
    | sudo tee /etc/systemd/system/$1.timer.d/overnight.conf
done
sudo systemctl daemon-reload
sudo systemctl restart apt-daily.timer apt-daily-upgrade.timer
systemctl list-timers apt-daily.timer apt-daily-upgrade.timer
```

`Persistent=false` stops Ubuntu from catching up right after startup. The drawback is
that a night with the computer off is skipped, so if that is usual for you, run
`sudo apt update && sudo apt upgrade` by hand now and then. Ubuntu's automatic updates
do not include Wine from WineHQ; that only changes when you upgrade it yourself.

To undo this, delete the two `overnight.conf` files, run `sudo systemctl daemon-reload`,
restart both timers, and run `sudo snap unset system refresh.timer`.
