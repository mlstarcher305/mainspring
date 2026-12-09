# M5 demo: control Mainspring from your phone

What you should see: a page on your phone that starts and stops playback, shows each clock's bar and beat as it
plays, and changes a clock's tempo; and an OSC message from a phone app doing the same. Note anything that feels
laggy or wrong; that counts as a failed demo whatever the tests say.

## 1. Get the build

Download **Mainspring-macOS** from the newest green CI run of the API pull request (see
[RUNNING-ON-MAC.md](RUNNING-ON-MAC.md#1-get-the-build)) and unzip it. Besides the app it now holds
`mainspringd` (the engine and API without a window) and a `www` folder with the phone page and the API docs.
Clear the download quarantine once:

```sh
xattr -dr com.apple.quarantine ~/Downloads/Mainspring
```

## 2. Start the API with your phone allowed

In Terminal:

```sh
cd ~/Downloads/Mainspring
./mainspringd --allow-remote
```

It prints a **Phone** link such as `http://192.168.1.20:7400/?token=3f9c…`. If macOS asks whether `mainspringd`
may accept incoming network connections, click **Allow**.

(`mainspringd` is silent: it runs the engine against a null output. When the desktop app serves the API, the
same steps make sound; the app's log shows the same link.)

## 3. Phone page

1. On your Mac, open <http://127.0.0.1:7400/>. You should see two clocks, **a** at 120 BPM in 4/4 and **b** at
   90 BPM in 7/8, and two tracks. No token is needed on the Mac itself.
2. On your phone (same Wi-Fi), open the Phone link. Add it to your home screen if you like; the token is
   remembered.
3. Tap **Play**. Both clocks count: a goes 1.1, 1.2, 1.3, 1.4, 2.1 …; b counts seven eighth-note beats per bar.
   The Mac page follows along, since both are clients of the same server.
4. Tap **+** on clock a a few times, or drag its slider. The tempo changes within a beat on both screens.
5. Tap **Stop**. Both clocks return to 1.1.
6. Try the link without `?token=…` on the phone: it must refuse to connect. That is the pairing working.

## 4. OSC

Use any OSC app on your phone (for example TouchOSC or "OSC Controller"), sending to your Mac's IP address, port
**7401**.

1. Pair once: send `/mainspring/pair` with one string argument, the token (the part after `token=`).
2. Send `/mainspring/transport/play` (no arguments, or a button that sends 1 then 0).
3. Send `/mainspring/clocks/setTempo` with arguments `a` and `150`. The phone page shows clock a at 150 BPM.
4. Send `/mainspring/transport/stop`.

Every OSC address is listed in the API reference at <http://127.0.0.1:7400/docs/>.

## 5. For an agent (optional, the M6 warm-up)

Point a fresh Claude Code session at the repo and ask it to write a script, using only `docs/API.md` and
`docs/api/reference.md`, that adds a MIDI track on clock b with a four-note melody and plays it. If it needed to
read anything else, tell me what; that is a docs gap.
