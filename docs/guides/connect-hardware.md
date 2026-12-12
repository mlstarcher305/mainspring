# Connect hardware

Three routes from a physical thing to Signalbox, from the least code to the
most control. All of them end in the same API calls.

| Your hardware | Route |
|---|---|
| Wi-Fi microcontroller (ESP32, Pico W, …) | OSC over UDP, or plain HTTP through the HTTP bridge extension |
| Anything on USB serial (Arduino, sensors) | An extension that reads the serial port |
| MIDI controller | A panel using Web MIDI in the browser |

## Wi-Fi microcontrollers

### OSC

Allow other devices (see [phone and OSC](phone-and-osc.md)), then from an
ESP32 with the Arduino core and the CNMAT
[OSC library](https://github.com/CNMAT/OSC):

```cpp
#include <WiFi.h>
#include <WiFiUdp.h>
#include <OSCMessage.h>

WiFiUDP udp;
const IPAddress signalbox(192, 168, 1, 20);   // your computer
const int port = 7401;

void send(OSCMessage& msg) {
  udp.beginPacket(signalbox, port);
  msg.send(udp);
  udp.endPacket();
  msg.empty();
}

void setup() {
  WiFi.begin("your-network", "your-password");
  while (WiFi.status() != WL_CONNECTED) delay(200);
  udp.begin(9000);
  OSCMessage pair("/signalbox/pair");
  pair.add("PASTE-THE-TOKEN-HERE");
  send(pair);
  pinMode(0, INPUT_PULLUP);                     // the BOOT button
}

void loop() {
  static bool was = true;
  bool now = digitalRead(0);
  if (was && !now) {
    OSCMessage play("/signalbox/transport/play");
    send(play);
  }
  was = now;
  // A knob on GPIO 34 sets clock a's tempo between 60 and 180 BPM.
  static int last = -1;
  int bpm = 60 + analogRead(34) * 120 / 4095;
  if (abs(bpm - last) > 1) {
    OSCMessage tempo("/signalbox/clocks/setTempo");
    tempo.add("a").add((float)bpm);
    send(tempo);
    last = bpm;
  }
  delay(10);
}
```

Pairing lasts until Signalbox restarts, so the sketch pairs on every boot.

### HTTP

If your board's HTTP client is easier than OSC, install the
[HTTP bridge](../../extensions/http-bridge/) extension with
`{ "host": "0.0.0.0" }` in its `config.json`. Then:

```cpp
#include <HTTPClient.h>
HTTPClient http;
http.begin("http://192.168.1.20:7410/tempo?clock=a&bpm=128");
http.POST("");
http.end();
```

It also answers `GET /state` with the transport and clocks as JSON. It has no
password: only open it on a network you trust.

## USB serial

Two bundled extensions cover the usual cases without writing code:

- **Serial in** (`extensions/serial-in`): the device prints lines such as `knob 512` or `button 1`, and
  `config.json` maps each name to an API call (a level, a parameter, play, stop). See its
  [README](../../extensions/serial-in/README.md).
- **Serial out** (`extensions/serial-out`): signal tracks drawn in Signalbox go to the device as lines
  of text, on time. See [SIGNALS.md](../SIGNALS.md).

For anything they do not cover, write your own. An extension can use any npm package; put it in the extension's
`node_modules`. With [serialport](https://serialport.io):

```
cd my-serial-extension && npm install serialport
```

`main.js`, reading lines such as `tempo 128` or `play` from an Arduino:

```js
import { SerialPort, ReadlineParser } from 'serialport';
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'serial' });

const port = new SerialPort({ path: '/dev/tty.usbmodem1101', baudRate: 115200 });
port.pipe(new ReadlineParser({ delimiter: '\n' })).on('data', async (line) => {
  const [cmd, value] = line.trim().split(/\s+/);
  try {
    if (cmd === 'play') await ms.transport.play();
    if (cmd === 'stop') await ms.transport.stop();
    if (cmd === 'tempo') await ms.clocks.setTempo({ clock: 'a', bpm: Number(value) });
  } catch (err) {
    console.error(line, err.message);
  }
});
port.on('error', (err) => {
  console.error(err.message);
  process.exit(1); // Signalbox restarts it with back-off, so unplugging and replugging recovers
});
```

The manifest needs `"permissions": ["transport", "clocks"]`. Going the other
way (lights or motors following the music) is the same shape: listen to
`clocks.tick` and write to the port.

## MIDI controllers

Browsers that support Web MIDI (Chrome, Edge, Firefox; not Safari) can read
a MIDI controller in an extension's panel. This maps CC 1 to 8 on channel 1
to the gain of the first eight tracks:

```html
<script type="module">
  import { connect } from '/sdk/index.js';
  const ms = await connect({ client: 'cc faders' });
  const { tracks } = await ms.tracks.list();
  const midi = await navigator.requestMIDIAccess();
  for (const input of midi.inputs.values()) {
    input.onmidimessage = ({ data: [status, cc, value] }) => {
      if (status !== 0xb0 || cc < 1 || cc > 8 || !tracks[cc - 1]) return;
      ms.tracks.update({ track: tracks[cc - 1].id, gain: (value / 127) * 1.5 });
    };
  }
</script>
```

Open the panel in Chrome on the computer with the controller plugged in.
The page needs to stay open while you use it.

## Where next

[Build an extension](build-an-extension.md) covers packaging any of these
properly, with configuration and tests.
