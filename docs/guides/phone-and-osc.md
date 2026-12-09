# Control Signalbox from a phone or an OSC app

Signalbox has two ways in from other devices: its WebSocket API (what the
phone page and your own web pages use) and OSC over UDP (what TouchOSC-style
apps and most creative-coding tools speak). Both are off for other devices
until you allow them, and both need the pairing token.

## 1. Let other devices in

In the app, switch on **Allow other devices**; it shows a token and a link
for your phone. Without the app:

```
./build/tools/signalboxd --allow-remote
```

It prints a **Phone** link such as `http://192.168.1.20:7400/?token=3f9c…`.
The token is stored in `~/.signalbox/api-token`; delete that file to make a
new one (every paired device then needs the new one).

## 2. The phone page

Open the Phone link on a phone on the same Wi-Fi. It shows the clocks and
tracks, a transport, and links to the panels of installed extensions (the
[tap tempo](../../extensions/tap-tempo/) panel is a good one to try). The
token is in the link, so bookmark it or add it to the home screen.

## 3. OSC

Send to the computer's address, UDP port **7401**.

1. **Pair once** per device: `/signalbox/pair` with the token as a string.
   Signalbox then accepts OSC from that device's address until it restarts.
2. **Call methods.** Each method's address is `/signalbox/` plus its name
   with the dot turned into a slash. Arguments are its parameters, in the
   order the reference's "OSC arguments" line gives:

| Address | Arguments | Does |
|---|---|---|
| `/signalbox/transport/play` | | play |
| `/signalbox/transport/stop` | | stop, back to the start |
| `/signalbox/transport/locate` | seconds | move the playhead |
| `/signalbox/clocks/setTempo` | clock, bpm | `"a" 128.0` |
| `/signalbox/clocks/setMeter` | clock, numerator, denominator | `"b" 7 8` |
| `/signalbox/tracks/update` | track, gain, pan, muted, solo, armed | `"bells" nil nil 1` mutes |
| `/signalbox/mixer/setParameter` | strip, slot, id, value | turn a knob on an instrument or effect |

The full list is in the [reference](../api/reference.md). Ints and floats are
interchangeable, and an OSC nil skips an optional parameter. Methods without
parameters ignore a single `0`, so a button that sends 1 on press and 0 on
release triggers once.

OSC has no replies. To read state or get events, use the WebSocket.

## 4. Your own control page

Any web page can use the API. A page Signalbox serves itself (an extension's
panel) connects back with no setup:

```html
<script type="module">
  import { connect } from '/sdk/index.js';
  const token = new URLSearchParams(location.search).get('token') ?? undefined;
  const ms = await connect({ token, client: 'my page' });
  document.querySelector('#play').onclick = () => ms.transport.play();
</script>
```

The easiest way to get a page served is to make it an extension's panel; see
[Build an extension](build-an-extension.md). A page served from anywhere else
must pass the token, and connects with
`connect({ url: 'ws://192.168.1.20:7400/api', token })`.

## Security in one paragraph

Until you allow other devices, Signalbox listens on 127.0.0.1 only. With
them allowed, every device and every web page not served by Signalbox needs
the token. File access (saving, opening, loading audio or Faust files from a
path) is never allowed from another device. Only allow other devices on a
network you trust.
