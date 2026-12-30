# RTL8812BU on a Linux PC: bring-up notes

State on 30 December 2026, branch `rtl8812bu-linux`. **Paused before step 2: nothing has been received or sent with this adapter on Linux yet.**
What the receiver can do and how it works is in [RTL8812BU.md](RTL8812BU.md).

Adapter: Cudy WU1400, USB ID `0bda:b812`, came up on USB 3 (5000 Mbit/s) by itself. PC: Fedora 44, kernel 7.3, i9-12900H.

## Checked

- `libt4u.so` builds for Linux and exports only `t4u_*`.
- `live` and the window build with the library and without it. Without it they say that the support is missing.
- The window finds the adapter, fixes the channel to 5878 MHz and switches off binding, VTX settings and the second adapter.
- `live -B` refuses binding and other channels with a reason. `osd_check` passes.

## Not checked

- Everything on the air: opening the adapter, the program in its chip, receiving, sending, picture, OSD, telemetry, recording.
- The change from USB 2 to USB 3 (`Run::usb3()` in `native/t4u/t4u.cpp`): this adapter was on USB 3 already.
- Moving the kernel's driver (`rtw88_8822bu`) aside. The code for it was read, not run.
- The Android app and the RTL8812EU after these changes: neither was built for Android or run with that adapter.

## Next steps

Run everything from the repository's folder. Go on only when a step works.

**0. Build**, if `build-pc/live` is not there: see "Linux PC" in [RTL8812BU.md](RTL8812BU.md). Without the packages on the PC, a container does it (its programs ran on the same Fedora version outside it):

```
podman build -t avatar-dev - <<'EOF'
FROM registry.fedoraproject.org/fedora:44
RUN dnf -y -q install gcc-c++ cmake ninja-build pkgconf-pkg-config libusb1-devel qt6-qtbase-devel libavcodec-free-devel libavutil-free-devel binutils
EOF
git submodule update --init && bash native/t4u/get_radio.sh
podman run --rm --security-opt label=disable -v "$PWD:$PWD" -w "$PWD" avatar-dev bash -c \
  'bash native/t4u/build-linux.sh && cmake -S pc -B build-pc && cmake --build build-pc -j8'
```

It builds for the processor it runs on, so build on the PC that will use it.

**1. Permission**, once. Then unplug the adapter and plug it in again. (For TP-Link's `2357` IDs use the window's button "Allow use of the adapter", which adds both rules.)

```
printf '%s\n' 'SUBSYSTEM=="usb", ATTR{idVendor}=="0bda", ATTR{idProduct}=="a81a|c812|c82c|b812", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/60-avatar-openrx.rules && sudo udevadm control --reload
```

**2. Listen only, sends nothing.** Goggles and VTX on 5878 MHz (allow "Extra channels" first) and linked, VTX with antenna and fan:

```
build-pc/live -L app/src/main/assets /dev/null 2>&1 | tee bringup.log
```

It should end with `IDS <goggles> <vtx>`. This shows that the adapter, USB 3, the chip's program and the decoder work. **Do not publish the IDs**, and do not commit `bringup.log`: they are all that is needed to imitate your equipment.

**3. Video. This transmits** at about 5850 to 5890 MHz, at the lowest power. Props off, goggles off, VTX on, check your local rules:

```
build-pc/live -g GOGGLES -v VTX app/src/main/assets - | mpv --profile=low-latency --demuxer=lavf --demuxer-lavf-format=hevc -
```

**4. The window:** `build-pc/avatar-openrx-gui --assets app/src/main/assets`. Picture, OSD, telemetry, recording, stop and start again, unplug while it runs.

**5. Ten minutes on the desk.** Write down pictures a second, lost blocks, link losses and restarts. To compare, from the table in [RTL8812BU.md](RTL8812BU.md): 100 pictures a second and 0.3 % lost on Android.

## If it does not work

| You see | Look at |
|---|---|
| "this user may not use the adapter yet" | step 1, and whether the adapter was plugged in again |
| "claim failed (adapter busy?)" | another program has it, or the kernel's driver: `sudo modprobe -r rtw88_8822bu` |
| "the adapter is on USB 2" | port, cable, hub; `lsusb -t` must show 5000M |
| the adapter disappears from USB | power: with the Archer T4U v3 a powered hub helped |
| "the program in the adapter stopped answering", "the changed firmware does not send" | the chip's program. It is made for one firmware version and was only run on an Archer T4U v3 |
| "no linked goggles and VTX were heard on this channel" | both on 5878 MHz and linked? Distance, antennas |
| a link, but a black window | FFmpeg without HEVC (Fedora's own may lack it; not checked). Try step 3 with `mpv`, or build with the full FFmpeg from RPM Fusion |

## Later

- AppImage: `appimage/build.sh` leaves this receiver out on purpose (`T4U_LIB=/none`). It needs a `libt4u.so` built inside its own container for `x86-64-v3`.
- Other channels, binding, VTX settings.
- **Sending to the goggles (VTX mode) with this chip: nobody has tried it.** `stream/` runs on the RTL8812EU only. Open questions, in this order:
  1. Does the RTL8812BU send one VHT80 MCS3 packet of 64,980 bytes, and with scrambler seed 71? The seed was seen with HT40 packets only.
  2. Can it hear the goggles' beacon while tuned to 5815 MHz, 80 MHz wide? The beacon would fold into the 20 MS/s capture.
  3. The chip's program must follow the goggles' clock. Today's `stream8822b_res.S` keeps its own; `stream/slottx.S` shows how it is done on the RTL8812EU. Registers cannot be written freely during the capture (RTL8812BU.md, "What we learned", 3).
