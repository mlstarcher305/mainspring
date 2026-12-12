# Serial in

Knobs, buttons, pedals and sensors on an Arduino (or any USB serial device) move things in Signalbox.
The device prints one line per reading; `config.json` says what each name does.

Kind: a **program** extension (it bridges a device to the API). It is for controls such as levels,
parameters, play and stop. It is not a way to play notes: a reading takes a few milliseconds to arrive
and act, and nothing of it runs in the audio path.

## What the device sends

One reading per line, at any baud rate you set:

```
knob 512
button 1
button          a bare name counts as 1
{"name":"knob","value":512}
```

Names are one word (letters, digits and `. _ - /`). A minimal Arduino sketch:

```cpp
int last = -1;
void setup() { Serial.begin(115200); pinMode(2, INPUT_PULLUP); }
void loop() {
  int v = analogRead(A0);
  if (abs(v - last) > 2) { Serial.print("knob "); Serial.println(v); last = v; }
  static int was = HIGH;
  int now = digitalRead(2);
  if (now != was) { Serial.print("button "); Serial.println(now == LOW ? 1 : 0); was = now; }
  delay(5);
}
```

## Settings

`config.json` beside the manifest (Settings > Extensions > Serial in > Show folder), or
`~/.signalbox/serial-in.json`:

```json
{
  "devices": [{ "path": "/dev/cu.usbmodem1101", "baud": 115200 }],
  "rateHz": 30,
  "map": {
    "knob":   { "call": "tracks.update", "params": { "track": "t1" }, "set": "gain", "from": [0, 1023], "to": [0, 1] },
    "button": { "call": "transport.play", "when": "rise" },
    "pedal":  { "call": "transport.stop", "when": "rise", "above": 512 }
  }
}
```

| Key | Meaning |
|---|---|
| `call` | Any API method. `signalbox commands` lists them, and `signalbox <group> <verb> --help` shows the parameters. |
| `params` | The call's fixed parameters, such as which track. Ids come from `signalbox tracks list`. |
| `set` | The parameter that takes the reading. Sent when the value changes, at most `rateHz` times a second; the latest value wins. |
| `from`, `to` | The device's range and the parameter's range. The value is kept inside `to`; either range may run backwards. |
| `round` | `true` sends whole numbers. |
| `when` | `"rise"` calls once each time the value goes above `above` (0.5 unless given), `"fall"` once each time it drops back. Without `when`, the call is made on every change. |

The log (Output in Settings > Extensions, or `signalbox ext logs org.signalbox.serial-in`) names every
reading it hears that nothing in `map` uses yet, which is the quick way to check the wiring. A device
that is unplugged is picked up again when it returns.

## Permissions

It asks for `transport`, `clocks`, `tracks`, `mixer` and `slots`. A call in another group (say
`theme.set`) is refused, and the log says which permission to add to `signalbox-extension.json`; after
adding it, press **Allow** in Settings > Extensions.

## For other extensions and panels

Every reading is also posted on the bus: topic `org.signalbox.serial-in`, data `{name, value}`, at most
`rateHz` times a second per name. Listen with `sb.on('bus.message', ...)`.
