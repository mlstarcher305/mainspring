// Generated from api/signalbox.openrpc.json by tools/apigen (gen-contract.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
import { describe, test } from 'node:test';
import { withServer, expectResult, expectError, expectEvent, expectOscAccepted } from './harness.mjs';

describe("session.hello", () => {
  test("example: Say hello", () => withServer([], (s) => expectResult(s, "session.hello", {"client":"my-script"}, {"app":"Signalbox","appVersion":"0.1.0","apiVersion":"0.1.0","sampleRate":48000,"capabilities":[],"local":true,"extension":null,"permissions":null}, ["/app","/apiVersion","/local"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "session.hello", { notAParam: 1 }, -32602)));
});

describe("transport.play", () => {
  test("example: Play", () => withServer([], (s) => expectResult(s, "transport.play", {}, {"playing":true,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0}}, ["/playing"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.play", {}, "transport.changed")));
  test("emits clocks.tick", () => withServer([], (s) => expectEvent(s, "transport.play", {}, "clocks.tick")));
  test("over OSC: Play", () => withServer([], (s) => expectOscAccepted(s, "transport.play", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.play", { notAParam: 1 }, -32602)));
});

describe("transport.stop", () => {
  test("example: Stop", () => withServer([{"method":"transport.play","params":{}}], (s) => expectResult(s, "transport.stop", {}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0}}, ["/playing"])));
  test("emits transport.changed", () => withServer([{"method":"transport.play","params":{}}], (s) => expectEvent(s, "transport.stop", {}, "transport.changed")));
  test("over OSC: Stop", () => withServer([{"method":"transport.play","params":{}}], (s) => expectOscAccepted(s, "transport.stop", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.stop", { notAParam: 1 }, -32602)));
});

describe("transport.get", () => {
  test("example: Read the transport", () => withServer([], (s) => expectResult(s, "transport.get", {}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0}}, ["/playing","/loop"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.get", { notAParam: 1 }, -32602)));
});

describe("transport.record", () => {
  test("example: Record", () => withServer([], (s) => expectResult(s, "transport.record", {"on":true}, {"playing":true,"recording":true,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0}}, ["/recording"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.record", {"on":true}, "transport.changed")));
  test("over OSC: Record", () => withServer([], (s) => expectOscAccepted(s, "transport.record", [true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.record", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.record", { notAParam: 1 }, -32602)));
});

describe("transport.locate", () => {
  test("example: Go to 2 seconds", () => withServer([], (s) => expectResult(s, "transport.locate", {"seconds":2}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":96000,"positionSeconds":2,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0}}, ["/positionSeconds"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.locate", {"seconds":2}, "transport.changed")));
  test("over OSC: Go to 2 seconds", () => withServer([], (s) => expectOscAccepted(s, "transport.locate", [2])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.locate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.locate", { notAParam: 1 }, -32602)));
});

describe("transport.setLoop", () => {
  test("example: Loop the first 4 seconds", () => withServer([], (s) => expectResult(s, "transport.setLoop", {"enabled":true,"startSeconds":0,"endSeconds":4}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":true,"startSeconds":0,"endSeconds":4}}, ["/loop"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setLoop", {"enabled":true,"startSeconds":0,"endSeconds":4}, "transport.changed")));
  test("over OSC: Loop the first 4 seconds", () => withServer([], (s) => expectOscAccepted(s, "transport.setLoop", [true,0,4])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.setLoop", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.setLoop", { notAParam: 1 }, -32602)));
});

describe("transport.setPunch", () => {
  test("example: Record only bars 3 and 4 (at 120 BPM)", () => withServer([], (s) => expectResult(s, "transport.setPunch", {"enabled":true,"inSeconds":4,"outSeconds":8}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0},"punch":{"enabled":true,"inSeconds":4,"outSeconds":8}}, ["/punch"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setPunch", {"enabled":true,"inSeconds":4,"outSeconds":8}, "transport.changed")));
  test("over OSC: Record only bars 3 and 4 (at 120 BPM)", () => withServer([], (s) => expectOscAccepted(s, "transport.setPunch", [true,4,8])));
  test("example: Punch out must come after punch in", () => withServer([], (s) => expectError(s, "transport.setPunch", {"enabled":true,"inSeconds":8,"outSeconds":4}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.setPunch", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.setPunch", { notAParam: 1 }, -32602)));
});

describe("transport.setCountIn", () => {
  test("example: Count one bar in", () => withServer([], (s) => expectResult(s, "transport.setCountIn", {"bars":1}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0},"countInBars":1}, ["/countInBars"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setCountIn", {"bars":1}, "transport.changed")));
  test("over OSC: Count one bar in", () => withServer([], (s) => expectOscAccepted(s, "transport.setCountIn", [1])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.setCountIn", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.setCountIn", { notAParam: 1 }, -32602)));
});

describe("transport.setMetronome", () => {
  test("example: Metronome on", () => withServer([], (s) => expectResult(s, "transport.setMetronome", {"on":true}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0},"metronome":true}, ["/metronome"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setMetronome", {"on":true}, "transport.changed")));
  test("over OSC: Metronome on", () => withServer([], (s) => expectOscAccepted(s, "transport.setMetronome", [true])));
  test("example: Click in the in-ears on outputs 3-4, a little quieter, following clock b", () => withServer([], (s) => expectResult(s, "transport.setMetronome", {"on":true,"output":3,"levelDb":-6,"clock":"b"}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0},"metronome":true,"click":{"output":3,"levelDb":-6,"clock":"b"}}, ["/metronome","/click"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setMetronome", {"on":true,"output":3,"levelDb":-6,"clock":"b"}, "transport.changed")));
  test("example: Outputs come in pairs", () => withServer([], (s) => expectError(s, "transport.setMetronome", {"on":true,"output":2}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.setMetronome", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.setMetronome", { notAParam: 1 }, -32602)));
});

describe("clocks.list", () => {
  test("example: List clocks", () => withServer([], (s) => expectResult(s, "clocks.list", {}, {"clocks":[{"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1},{"id":"b","bpm":90,"meter":{"numerator":7,"denominator":8},"link":null,"quarter":0,"bar":1,"beat":1}]}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.list", { notAParam: 1 }, -32602)));
});

describe("clocks.get", () => {
  test("example: Read clock a", () => withServer([], (s) => expectResult(s, "clocks.get", {"clock":"a"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.get", { notAParam: 1 }, -32602)));
});

describe("clocks.add", () => {
  test("example: Add a 5/4 clock at 100 BPM", () => withServer([], (s) => expectResult(s, "clocks.add", {"bpm":100,"numerator":5,"denominator":4,"id":"c"}, {"id":"c","bpm":100,"meter":{"numerator":5,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id","/bpm","/meter"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.add", {"bpm":100,"numerator":5,"denominator":4,"id":"c"}, "clocks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.add", { notAParam: 1 }, -32602)));
});

describe("clocks.setTempo", () => {
  test("example: Set clock a to 132 BPM", () => withServer([], (s) => expectResult(s, "clocks.setTempo", {"clock":"a","bpm":132}, {"id":"a","bpm":132,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id","/bpm","/link"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setTempo", {"clock":"a","bpm":132}, "clocks.changed")));
  test("over OSC: Set clock a to 132 BPM", () => withServer([], (s) => expectOscAccepted(s, "clocks.setTempo", ["a",132])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setTempo", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setTempo", { notAParam: 1 }, -32602)));
});

describe("clocks.setMeter", () => {
  test("example: Put clock b in 5/8", () => withServer([], (s) => expectResult(s, "clocks.setMeter", {"clock":"b","numerator":5,"denominator":8}, {"id":"b","bpm":90,"meter":{"numerator":5,"denominator":8},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id","/meter"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setMeter", {"clock":"b","numerator":5,"denominator":8}, "clocks.changed")));
  test("over OSC: Put clock b in 5/8", () => withServer([], (s) => expectOscAccepted(s, "clocks.setMeter", ["b",5,8])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setMeter", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setMeter", { notAParam: 1 }, -32602)));
});

describe("clocks.setKey", () => {
  test("example: Put clock a in D minor", () => withServer([], (s) => expectResult(s, "clocks.setKey", {"clock":"a","root":2,"scale":"minor"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"key":{"root":2,"scale":"minor","name":"D Minor"}}, [])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setKey", {"clock":"a","root":2,"scale":"minor"}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setKey", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setKey", { notAParam: 1 }, -32602)));
});

describe("clocks.keyChords", () => {
  test("example: The chords of D minor", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":2,"scale":"minor"}}], (s) => expectResult(s, "clocks.keyChords", {"clock":"a"}, {"clock":"a","key":{"root":2,"scale":"minor"},"chords":[{"step":1,"root":2,"type":"min","name":"Dm"},{"step":2,"root":4,"type":"dim","name":"Edim"},{"step":3,"root":5,"type":"maj","name":"F"},{"step":4,"root":7,"type":"min","name":"Gm"},{"step":5,"root":9,"type":"min","name":"Am"},{"step":6,"root":10,"type":"maj","name":"A#"},{"step":7,"root":0,"type":"maj","name":"C"}]}, [])));
  test("example: A clock with no key has none", () => withServer([], (s) => expectError(s, "clocks.keyChords", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.keyChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.keyChords", { notAParam: 1 }, -32602)));
});

describe("clocks.progressions", () => {
  test("example: In A minor", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":9,"scale":"minor"}}], (s) => expectResult(s, "clocks.progressions", {"clock":"a"}, {"clock":"a","key":{"root":9,"scale":"minor"},"progressions":[{"bars":4,"name":"","steps":[1,5,6,4],"text":"Am | Em | F | Dm"},{"bars":4,"name":"","steps":[1,6,4,5],"text":"Am | F | Dm | Em"},{"bars":4,"name":"","steps":[6,4,1,5],"text":"F | Dm | Am | Em"},{"bars":4,"name":"","steps":[1,4,5,4],"text":"Am | Dm | Em | Dm"},{"bars":4,"name":"","steps":[1,7,6,5],"text":"Am | G | F | Em"},{"bars":4,"name":"","steps":[2,5,1,6],"text":"Bm7b5 | Em7 | Am7 | Fmaj7"},{"bars":4,"name":"","steps":[1,6,2,5],"text":"Am7 | Fmaj7 | Bm7b5 | Em7"},{"bars":4,"name":"","steps":[1,4,6,5],"text":"Am | Dm | F | Em"},{"bars":4,"name":"","steps":[6,5,4,5],"text":"F | Em | Dm | Em"},{"bars":4,"name":"","steps":[4,1,5,6],"text":"Dm | Am | Em | F"},{"bars":4,"name":"","steps":[6,2,5,1],"text":"Fmaj7 | Bm7b5 | Em7 | Am7"},{"bars":4,"name":"","steps":[4,5,3,6],"text":"Dm7 | Em7 | Cmaj7 | Fmaj7"},{"bars":8,"name":"Canon","steps":[1,5,6,3,4,1,4,5],"text":"Am | Em | F | C | Dm | Am | Dm | Em"},{"bars":12,"name":"Twelve-bar blues","steps":[1,1,1,1,4,4,1,1,5,4,1,5],"text":"Am | Am | Am | Am | Dm | Dm | Am | Am | Em | Dm | Am | Em"}]}, ["/key","/progressions/0/text"])));
  test("example: A clock with no key has none", () => withServer([], (s) => expectError(s, "clocks.progressions", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.progressions", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.progressions", { notAParam: 1 }, -32602)));
});

describe("clocks.chordNumerals", () => {
  test("example: Four chords in C major", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.writeChords","params":{"clock":"a","text":"C | G7 | Am | Bb"}}], (s) => expectResult(s, "clocks.chordNumerals", {"clock":"a"}, {"chords":[{"at":0,"inKey":true,"key":{"root":0,"scale":"major"},"name":"C","numeral":"I"},{"at":4,"inKey":true,"key":{"root":0,"scale":"major"},"name":"G7","numeral":"V7"},{"at":8,"inKey":true,"key":{"root":0,"scale":"major"},"name":"Am","numeral":"vi"},{"at":12,"inKey":false,"key":{"root":0,"scale":"major"},"name":"A#","numeral":"bVII"}],"clock":"a","text":"I V7 vi bVII"}, ["/text","/chords/1/numeral","/chords/3/inKey"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.chordNumerals", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.chordNumerals", { notAParam: 1 }, -32602)));
});

describe("clocks.chordChart", () => {
  test("example: Eight bars in C major", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.writeChords","params":{"clock":"a","text":"C | C | F G | G7 | Am | Am | F | G7"}}], (s) => expectResult(s, "clocks.chordChart", {"clock":"a"}, {"clock":"a","text":"C Major, 120 BPM, 4/4\n\n| C | % | F G | G7 |\n| Am | % | F | G7 |\n"}, ["/clock","/text"])));
  test("example: The same by place in the key", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.writeChords","params":{"clock":"a","text":"C | C | F G | G7 | Am | Am | F | G7"}}], (s) => expectResult(s, "clocks.chordChart", {"clock":"a","numerals":true}, {"clock":"a","text":"C Major, 120 BPM, 4/4\n\n| I | % | IV V | V7 |\n| vi | % | IV | V7 |\n"}, ["/text"])));
  test("example: A clock without chords has no chart", () => withServer([], (s) => expectError(s, "clocks.chordChart", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.chordChart", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.chordChart", { notAParam: 1 }, -32602)));
});

describe("clocks.writeChart", () => {
  test("example: A verse and a chorus", () => withServer([], (s) => expectResult(s, "clocks.writeChart", {"clock":"a","text":"Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |"}, {"clock":{"bar":1,"beat":1,"bpm":120,"chords":[{"at":0,"name":"C","root":0,"type":"maj"},{"at":8,"name":"F","root":5,"type":"maj"},{"at":10,"name":"G","root":7,"type":"maj"},{"at":12,"name":"G7","root":7,"type":"7"},{"at":16,"name":"Am","root":9,"type":"min"},{"at":20,"name":"F","root":5,"type":"maj"},{"at":24,"name":"C","root":0,"type":"maj"},{"at":28,"name":"G","root":7,"type":"maj"}],"id":"a","link":null,"meter":{"denominator":4,"numerator":4},"quarter":0},"end":32,"markers":[{"colour":0,"end":null,"id":"m1","name":"Verse","seconds":0},{"colour":1,"end":null,"id":"m2","name":"Chorus","seconds":8}]}, ["/end","/markers/0/name","/markers/1/name","/markers/1/seconds","/clock/chords/0/name","/clock/chords/4/name"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.writeChart", {"clock":"a","text":"Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |"}, "clocks.changed")));
  test("emits markers.changed", () => withServer([], (s) => expectEvent(s, "clocks.writeChart", {"clock":"a","text":"Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |"}, "markers.changed")));
  test("example: A chart without chords is refused", () => withServer([], (s) => expectError(s, "clocks.writeChart", {"clock":"a","text":"Verse\nChorus"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.writeChart", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.writeChart", { notAParam: 1 }, -32602)));
});

describe("clocks.setTuning", () => {
  test("example: Put clock a in quarter tones around A 440", () => withServer([], (s) => expectResult(s, "clocks.setTuning", {"clock":"a","preset":"24equal","root":69}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"tuning":{"id":"24equal","name":"24 equal steps (quarter tones)","root":69,"cents":[50,100,150,200,250,300,350,400,450,500,550,600,650,700,750,800,850,900,950,1000,1050,1100,1150,1200],"a4":440}}, ["/tuning"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setTuning", {"clock":"a","preset":"24equal","root":69}, "clocks.changed")));
  test("example: Tune clock a to A = 432 Hz, still in twelve equal steps", () => withServer([], (s) => expectResult(s, "clocks.setTuning", {"clock":"a","a4":432}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"tuning":{"name":"Twelve equal steps","root":60,"cents":[],"a4":432}}, ["/tuning"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setTuning", {"clock":"a","a4":432}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setTuning", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setTuning", { notAParam: 1 }, -32602)));
});

describe("clocks.tunings", () => {
  test("example: Just intonation comes first", () => withServer([], (s) => expectResult(s, "clocks.tunings", {}, {"tunings":[{"id":"just","name":"Just intonation","cents":[111.731285,203.910002,315.641287,386.313714,498.044999,590.223716,701.955001,813.686286,884.358713,1017.596288,1088.268715,1200]}]}, ["/tunings/0/id","/tunings/0/cents"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.tunings", { notAParam: 1 }, -32602)));
});

describe("clocks.setKeyChanges", () => {
  test("example: Go up a tone at bar 9 of clock a", () => withServer([], (s) => expectResult(s, "clocks.setKeyChanges", {"clock":"a","changes":[{"at":32,"root":2,"scale":"major"}]}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"keyChanges":[{"at":32,"root":2,"scale":"major","name":"D Major"}]}, [])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setKeyChanges", {"clock":"a","changes":[{"at":32,"root":2,"scale":"major"}]}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setKeyChanges", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setKeyChanges", { notAParam: 1 }, -32602)));
});

describe("clocks.setChords", () => {
  test("example: Four bars: C, A minor, F major seventh, G seventh", () => withServer([], (s) => expectResult(s, "clocks.setChords", {"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":9,"type":"min"},{"at":8,"root":5,"type":"maj7"},{"at":12,"root":7,"type":"7"}]}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":4,"root":9,"type":"min","name":"Am"},{"at":8,"root":5,"type":"maj7","name":"Fmaj7"},{"at":12,"root":7,"type":"7","name":"G7"}]}, [])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setChords", {"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":9,"type":"min"},{"at":8,"root":5,"type":"maj7"},{"at":12,"root":7,"type":"7"}]}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setChords", { notAParam: 1 }, -32602)));
});

describe("clocks.colourChords", () => {
  test("example: C G Am F with the sevenths of C major", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectResult(s, "clocks.colourChords", {"clock":"a"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj7","name":"Cmaj7"},{"at":4,"root":7,"type":"7","name":"G7"},{"at":8,"root":9,"type":"m7","name":"Am7"},{"at":12,"root":5,"type":"maj7","name":"Fmaj7"}],"key":{"root":0,"scale":"major","name":"C Major"}}, ["/chords"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectEvent(s, "clocks.colourChords", {"clock":"a"}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.colourChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.colourChords", { notAParam: 1 }, -32602)));
});

describe("clocks.stepBass", () => {
  test("example: C G Am F with the bass walking down", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectResult(s, "clocks.stepBass", {"clock":"a"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":4,"root":7,"type":"maj","bass":11,"name":"G/B"},{"at":8,"root":9,"type":"min","name":"Am"},{"at":12,"root":5,"type":"maj","name":"F"}]}, ["/chords"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectEvent(s, "clocks.stepBass", {"clock":"a"}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.stepBass", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.stepBass", { notAParam: 1 }, -32602)));
});

describe("clocks.fitParts", () => {
  test("example: The bells follow a new chord", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"clocks.writeChords","params":{"clock":"b","text":"Dm"}}], (s) => expectResult(s, "clocks.fitParts", {"clock":"b"}, {"clock":"b","clips":1,"notes":2}, ["/clips","/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"clocks.writeChords","params":{"clock":"b","text":"Dm"}}], (s) => expectEvent(s, "clocks.fitParts", {"clock":"b"}, "clips.changed")));
  test("example: A clock without chords", () => withServer([], (s) => expectError(s, "clocks.fitParts", {"clock":"b"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.fitParts", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.fitParts", { notAParam: 1 }, -32602)));
});

describe("clocks.paceChords", () => {
  test("example: A chord every two bars", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectResult(s, "clocks.paceChords", {"clock":"a","factor":2}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":8,"root":7,"type":"maj","name":"G"},{"at":16,"root":9,"type":"min","name":"Am"},{"at":24,"root":5,"type":"maj","name":"F"}]}, ["/chords"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectEvent(s, "clocks.paceChords", {"clock":"a","factor":2}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.paceChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.paceChords", { notAParam: 1 }, -32602)));
});

describe("clocks.pushChords", () => {
  test("example: Every change an eighth early", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectResult(s, "clocks.pushChords", {"clock":"a"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":3.5,"root":7,"type":"maj","name":"G"},{"at":7.5,"root":9,"type":"min","name":"Am"},{"at":11.5,"root":5,"type":"maj","name":"F"}]}, ["/chords"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"},{"at":8,"root":9,"type":"min"},{"at":12,"root":5,"type":"maj"}]}}], (s) => expectEvent(s, "clocks.pushChords", {"clock":"a"}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.pushChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.pushChords", { notAParam: 1 }, -32602)));
});

describe("clocks.repeatChords", () => {
  test("example: Two bars of C and G fill eight", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"}]}}], (s) => expectResult(s, "clocks.repeatChords", {"clock":"a","from":0,"to":8,"until":16}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":4,"root":7,"type":"maj","name":"G"},{"at":8,"root":0,"type":"maj","name":"C"},{"at":12,"root":7,"type":"maj","name":"G"}]}, ["/chords"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"},{"at":4,"root":7,"type":"maj"}]}}], (s) => expectEvent(s, "clocks.repeatChords", {"clock":"a","from":0,"to":8,"until":16}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.repeatChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.repeatChords", { notAParam: 1 }, -32602)));
});

describe("clocks.writeChords", () => {
  test("example: Four bars typed from the start", () => withServer([], (s) => expectResult(s, "clocks.writeChords", {"clock":"a","text":"C Am Fmaj7 G7"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":4,"root":9,"type":"min","name":"Am"},{"at":8,"root":5,"type":"maj7","name":"Fmaj7"},{"at":12,"root":7,"type":"7","name":"G7"}]}, [])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.writeChords", {"clock":"a","text":"C Am Fmaj7 G7"}, "clocks.changed")));
  test("example: The same progression by numerals, in G major", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":7,"scale":"major"}}], (s) => expectResult(s, "clocks.writeChords", {"clock":"a","text":"I V | vi IV"}, {"bar":1,"beat":1,"bpm":120,"chords":[{"at":0,"name":"G","root":7,"type":"maj"},{"at":2,"name":"D","root":2,"type":"maj"},{"at":4,"name":"Em","root":4,"type":"min"},{"at":6,"name":"C","root":0,"type":"maj"}],"id":"a","key":{"name":"G Major","root":7,"scale":"major"},"link":null,"meter":{"denominator":4,"numerator":4},"quarter":0}, ["/chords/0/name","/chords/1/name","/chords/2/name","/chords/3/name"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":7,"scale":"major"}}], (s) => expectEvent(s, "clocks.writeChords", {"clock":"a","text":"I V | vi IV"}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.writeChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.writeChords", { notAParam: 1 }, -32602)));
});

describe("clocks.chordsFromClip", () => {
  test("example: C then A minor, played as block chords", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":48},{"start":0,"length":4,"pitch":64},{"start":0,"length":4,"pitch":67},{"start":4,"length":4,"pitch":57},{"start":4,"length":4,"pitch":60},{"start":4,"length":4,"pitch":64}]}}], (s) => expectResult(s, "clocks.chordsFromClip", {"track":"drums","clip":"c1"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"chords":[{"at":0,"root":0,"type":"maj","name":"C"},{"at":4,"root":9,"type":"min","name":"Am"}]}, ["/chords/0/name","/chords/1/name","/chords/1/at"])));
  test("emits clocks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":48},{"start":0,"length":4,"pitch":64},{"start":0,"length":4,"pitch":67},{"start":4,"length":4,"pitch":57},{"start":4,"length":4,"pitch":60},{"start":4,"length":4,"pitch":64}]}}], (s) => expectEvent(s, "clocks.chordsFromClip", {"track":"drums","clip":"c1"}, "clocks.changed")));
  test("example: A clip with no chords in it is refused", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60}]}}], (s) => expectError(s, "clocks.chordsFromClip", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.chordsFromClip", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.chordsFromClip", { notAParam: 1 }, -32602)));
});

describe("clocks.chordsFromParts", () => {
  test("example: A bass note and two notes above it make a chord", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Pad","clock":"b"}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":36,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":64,"velocity":0.8},{"start":0,"length":4,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clocks.chordsFromParts", {"clock":"b"}, {"bar":1,"beat":1,"bpm":90,"chords":[{"at":0,"name":"C","root":0,"type":"maj"}],"id":"b","link":null,"meter":{"denominator":8,"numerator":7},"quarter":0}, ["/chords/0/name"])));
  test("emits clocks.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Pad","clock":"b"}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":36,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":64,"velocity":0.8},{"start":0,"length":4,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clocks.chordsFromParts", {"clock":"b"}, "clocks.changed")));
  test("example: No parts, no chords", () => withServer([], (s) => expectError(s, "clocks.chordsFromParts", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.chordsFromParts", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.chordsFromParts", { notAParam: 1 }, -32602)));
});

describe("clocks.keyFromParts", () => {
  test("example: A bass on E and A under a tune on the white keys reads as A minor", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Bass","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":57},{"start":2,"length":1,"pitch":59},{"start":3,"length":1,"pitch":60},{"start":4,"length":1,"pitch":62},{"start":5,"length":1,"pitch":64},{"start":6,"length":0.5,"pitch":65},{"start":6.5,"length":0.5,"pitch":67},{"start":7,"length":1,"pitch":69}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":52},{"start":4,"length":4,"pitch":45}]}}], (s) => expectResult(s, "clocks.keyFromParts", {"clock":"a"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"key":{"root":9,"scale":"minor","name":"A Minor"}}, ["/key/root","/key/scale"])));
  test("emits clocks.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Bass","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":57},{"start":2,"length":1,"pitch":59},{"start":3,"length":1,"pitch":60},{"start":4,"length":1,"pitch":62},{"start":5,"length":1,"pitch":64},{"start":6,"length":0.5,"pitch":65},{"start":6.5,"length":0.5,"pitch":67},{"start":7,"length":1,"pitch":69}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":52},{"start":4,"length":4,"pitch":45}]}}], (s) => expectEvent(s, "clocks.keyFromParts", {"clock":"a"}, "clocks.changed")));
  test("example: No parts, no key", () => withServer([], (s) => expectError(s, "clocks.keyFromParts", {"clock":"b"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromParts", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromParts", { notAParam: 1 }, -32602)));
});

describe("clocks.keyFromChords", () => {
  test("example: Am, F, C and G opening on Am read as A minor", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"Am | F | C | G"}}], (s) => expectResult(s, "clocks.keyFromChords", {"clock":"a"}, {"bar":1,"beat":1,"bpm":120,"chords":[{"at":0,"name":"Am","root":9,"type":"min"},{"at":4,"name":"F","root":5,"type":"maj"},{"at":8,"name":"C","root":0,"type":"maj"},{"at":12,"name":"G","root":7,"type":"maj"}],"id":"a","key":{"name":"A Minor","root":9,"scale":"minor"},"link":null,"meter":{"denominator":4,"numerator":4},"quarter":0}, ["/key/root","/key/scale"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"Am | F | C | G"}}], (s) => expectEvent(s, "clocks.keyFromChords", {"clock":"a"}, "clocks.changed")));
  test("example: Without chords it is refused", () => withServer([], (s) => expectError(s, "clocks.keyFromChords", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromChords", { notAParam: 1 }, -32602)));
});

describe("clocks.keyFromClip", () => {
  test("example: A tune that sits on A, C and E reads as A minor", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":57},{"start":2,"length":1,"pitch":59},{"start":3,"length":1,"pitch":60},{"start":4,"length":1,"pitch":62},{"start":5,"length":1,"pitch":64},{"start":6,"length":0.5,"pitch":65},{"start":6.5,"length":0.5,"pitch":67},{"start":7,"length":1,"pitch":69},{"start":0,"length":4,"pitch":52},{"start":4,"length":4,"pitch":45}]}}], (s) => expectResult(s, "clocks.keyFromClip", {"track":"drums","clip":"c1"}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"key":{"root":9,"scale":"minor","name":"A Minor"}}, ["/key/root","/key/scale"])));
  test("emits clocks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":57},{"start":2,"length":1,"pitch":59},{"start":3,"length":1,"pitch":60},{"start":4,"length":1,"pitch":62},{"start":5,"length":1,"pitch":64},{"start":6,"length":0.5,"pitch":65},{"start":6.5,"length":0.5,"pitch":67},{"start":7,"length":1,"pitch":69},{"start":0,"length":4,"pitch":52},{"start":4,"length":4,"pitch":45}]}}], (s) => expectEvent(s, "clocks.keyFromClip", {"track":"drums","clip":"c1"}, "clocks.changed")));
  test("example: One note says too little", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60}]}}], (s) => expectError(s, "clocks.keyFromClip", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromClip", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.keyFromClip", { notAParam: 1 }, -32602)));
});

describe("clocks.tempoFromClip", () => {
  test("example: A 1.6 second sample as one bar of 7/8", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clocks.tempoFromClip", {"track":"bells","clip":"c1","bars":1}, {"id":"b","bpm":131.25,"meter":{"numerator":7,"denominator":8},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id","/bpm"])));
  test("emits clocks.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clocks.tempoFromClip", {"track":"bells","clip":"c1","bars":1}, "clocks.changed")));
  test("example: A MIDI clip has no length of its own to go by", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectError(s, "clocks.tempoFromClip", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.tempoFromClip", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.tempoFromClip", { notAParam: 1 }, -32602)));
});

describe("clocks.setTempoChanges", () => {
  test("example: Ramp clock a from 120 to 140 over eight bars", () => withServer([], (s) => expectResult(s, "clocks.setTempoChanges", {"clock":"a","tempos":[{"at":0,"bpm":120,"ramp":true},{"at":32,"bpm":140}]}, {"id":"a","bpm":120,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"tempos":[{"at":0,"bpm":120,"ramp":true},{"at":32,"bpm":140,"ramp":false}]}, ["/id","/tempos"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setTempoChanges", {"clock":"a","tempos":[{"at":0,"bpm":120,"ramp":true},{"at":32,"bpm":140}]}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setTempoChanges", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setTempoChanges", { notAParam: 1 }, -32602)));
});

describe("clocks.slowEnding", () => {
  test("example: The last two bars slow to 70 percent", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}}], (s) => expectResult(s, "clocks.slowEnding", {"clock":"a"}, {"bar":1,"beat":1,"bpm":120,"id":"a","link":null,"meter":{"denominator":4,"numerator":4},"quarter":0,"tempos":[{"at":0,"bpm":120,"ramp":false},{"at":8,"bpm":120,"ramp":true},{"at":16,"bpm":84,"ramp":false}]}, ["/tempos"])));
  test("emits clocks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}}], (s) => expectEvent(s, "clocks.slowEnding", {"clock":"a"}, "clocks.changed")));
  test("example: Nothing plays on the clock yet", () => withServer([], (s) => expectError(s, "clocks.slowEnding", {"clock":"a"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.slowEnding", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.slowEnding", { notAParam: 1 }, -32602)));
});

describe("clocks.setMeterChanges", () => {
  test("example: Clock b in 4/4, with a bar of 7/8 at bar 9", () => withServer([], (s) => expectResult(s, "clocks.setMeterChanges", {"clock":"b","meters":[{"bar":1,"numerator":4,"denominator":4},{"bar":9,"numerator":7,"denominator":8},{"bar":10,"numerator":4,"denominator":4}]}, {"id":"b","bpm":90,"meter":{"numerator":4,"denominator":4},"link":null,"quarter":0,"bar":1,"beat":1,"meters":[{"bar":1,"numerator":4,"denominator":4},{"bar":9,"numerator":7,"denominator":8},{"bar":10,"numerator":4,"denominator":4}]}, ["/id","/meters"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.setMeterChanges", {"clock":"b","meters":[{"bar":1,"numerator":4,"denominator":4},{"bar":9,"numerator":7,"denominator":8},{"bar":10,"numerator":4,"denominator":4}]}, "clocks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.setMeterChanges", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.setMeterChanges", { notAParam: 1 }, -32602)));
});

describe("clocks.link", () => {
  test("example: Lock b to a at 3:4", () => withServer([], (s) => expectResult(s, "clocks.link", {"clock":"b","parent":"a","ratio":0.75}, {"id":"b","bpm":90,"meter":{"numerator":7,"denominator":8},"link":{"parent":"a","ratio":0.75},"quarter":0,"bar":1,"beat":1}, ["/id","/link"])));
  test("emits clocks.changed", () => withServer([], (s) => expectEvent(s, "clocks.link", {"clock":"b","parent":"a","ratio":0.75}, "clocks.changed")));
  test("over OSC: Lock b to a at 3:4", () => withServer([], (s) => expectOscAccepted(s, "clocks.link", ["b","a",0.75])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.link", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.link", { notAParam: 1 }, -32602)));
});

describe("clocks.unlink", () => {
  test("example: Free clock b", () => withServer([{"method":"clocks.link","params":{"clock":"b","parent":"a","ratio":0.75}}], (s) => expectResult(s, "clocks.unlink", {"clock":"b"}, {"id":"b","bpm":90,"meter":{"numerator":7,"denominator":8},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id","/link"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.link","params":{"clock":"b","parent":"a","ratio":0.75}}], (s) => expectEvent(s, "clocks.unlink", {"clock":"b"}, "clocks.changed")));
  test("over OSC: Free clock b", () => withServer([{"method":"clocks.link","params":{"clock":"b","parent":"a","ratio":0.75}}], (s) => expectOscAccepted(s, "clocks.unlink", ["b"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clocks.unlink", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clocks.unlink", { notAParam: 1 }, -32602)));
});

describe("tracks.list", () => {
  test("example: List tracks", () => withServer([], (s) => expectResult(s, "tracks.list", {}, {"tracks":[{"id":"drums","name":"drums","kind":"midi","clock":"a","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false},{"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false}]}, ["/tracks/0/id","/tracks/1/id"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.list", { notAParam: 1 }, -32602)));
});

describe("tracks.get", () => {
  test("example: Read the drums", () => withServer([], (s) => expectResult(s, "tracks.get", {"track":"drums"}, {"id":"drums","name":"drums","kind":"midi","clock":"a","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"click","loaded":"click","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/id","/kind","/slots/0/kind"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.get", { notAParam: 1 }, -32602)));
});

describe("tracks.add", () => {
  test("example: Add a MIDI track on clock b", () => withServer([], (s) => expectResult(s, "tracks.add", {"kind":"midi","name":"Lead","clock":"b"}, {"id":"t1","name":"Lead","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/name","/kind","/clock"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.add", {"kind":"midi","name":"Lead","clock":"b"}, "tracks.changed")));
  test("over OSC: Add a MIDI track on clock b", () => withServer([], (s) => expectOscAccepted(s, "tracks.add", ["midi","Lead","b"])));
  test("example: Refused in show-safe mode", () => withServer([{"method":"show.set","params":{"safe":true}}], (s) => expectError(s, "tracks.add", {"kind":"midi"}, 1010)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.add", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.add", { notAParam: 1 }, -32602)));
});

describe("tracks.duplicate", () => {
  test("example: A second bells track", () => withServer([], (s) => expectResult(s, "tracks.duplicate", {"track":"bells"}, {"armed":false,"clips":[],"clock":"b","gain":0.8,"id":"t3","input":{"left":-1,"midi":false,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"bells 2","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Basic synth","loading":false,"name":"synth","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false}, ["/name","/kind","/clock"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.duplicate", {"track":"bells"}, "tracks.changed")));
  test("over OSC: A second bells track", () => withServer([], (s) => expectOscAccepted(s, "tracks.duplicate", ["bells"])));
  test("example: Without its clips", () => withServer([], (s) => expectResult(s, "tracks.duplicate", {"track":"drums","clips":false}, {"armed":false,"clips":[],"clock":"a","gain":0.8,"id":"t3","input":{"left":-1,"midi":false,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"drums 2","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Basic synth","loading":false,"name":"synth","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false}, ["/name","/clips"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.duplicate", {"track":"drums","clips":false}, "tracks.changed")));
  test("example: No such track", () => withServer([], (s) => expectError(s, "tracks.duplicate", {"track":"nothing"}, 1001)));
  test("example: Refused in show-safe mode", () => withServer([{"method":"show.set","params":{"safe":true}}], (s) => expectError(s, "tracks.duplicate", {"track":"bells"}, 1010)));
  test("example: The bells again, an octave up", () => withServer([], (s) => expectResult(s, "tracks.duplicate", {"track":"bells","transpose":12}, {"armed":false,"clips":[],"clock":"b","gain":0.8,"id":"t3","input":{"left":-1,"midi":false,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"bells +12","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Basic synth","loading":false,"name":"synth","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false}, ["/name","/clock","/kind"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.duplicate", {"track":"bells","transpose":12}, "tracks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.duplicate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.duplicate", { notAParam: 1 }, -32602)));
});

describe("tracks.transpose", () => {
  test("example: The bells an octave down", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "tracks.transpose", {"track":"bells","semitones":-12}, {"clips":1,"track":{"armed":false,"clips":[{"id":"c1","lane":0,"length":4,"muted":false,"name":"bells","notes":[{"length":1,"pitch":48,"start":0,"velocity":0.8},{"length":1,"pitch":52,"start":1,"velocity":0.8},{"length":2,"pitch":55,"start":2,"velocity":0.8}],"start":0,"type":"midi"}],"clock":"b","gain":0.8,"id":"bells","input":{"left":-1,"midi":false,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"bells","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Basic synth","loading":false,"name":"synth","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false}}, ["/clips"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "tracks.transpose", {"track":"bells","semitones":-12}, "clips.changed")));
  test("example: A track without notes", () => withServer([], (s) => expectError(s, "tracks.transpose", {"track":"bells","semitones":12}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.transpose", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.transpose", { notAParam: 1 }, -32602)));
});

describe("tracks.swapClips", () => {
  test("example: The drums track's line on a new track", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectResult(s, "tracks.swapClips", {"track":"drums","with":"t3"}, {"clips":1,"tracks":[{"armed":false,"clips":[],"clock":"a","gain":0.8,"id":"drums","input":{"left":-1,"midi":false,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"drums","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Click","loading":false,"name":"click","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false},{"armed":false,"clips":[{"id":"c1","lane":0,"length":4,"muted":false,"name":"drums","notes":[{"length":1,"pitch":60,"start":0,"velocity":0.8}],"start":0,"type":"midi"}],"clock":"a","gain":0.8,"id":"t3","input":{"left":-1,"midi":true,"right":-1},"kind":"midi","look":{"colour":"","editor":"piano-roll","holds":["midi"],"kindName":"MIDI","lane":"notes"},"midiEffects":[],"monitor":"auto","muted":false,"name":"Keys","pan":0,"player":"stretch","slots":[{"bypassedForCpu":false,"error":"","index":0,"kind":"builtin","loaded":"Basic synth","loading":false,"name":"synth","sandbox":false},{"bypassedForCpu":false,"error":"","index":1,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":2,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":3,"kind":"","loaded":"","loading":false,"name":"","sandbox":false},{"bypassedForCpu":false,"error":"","index":4,"kind":"","loaded":"","loading":false,"name":"","sandbox":false}],"solo":false}]}, ["/clips","/tracks/0/id","/tracks/1/id"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectEvent(s, "tracks.swapClips", {"track":"drums","with":"t3"}, "clips.changed")));
  test("example: Tracks on different clocks cannot trade", () => withServer([], (s) => expectError(s, "tracks.swapClips", {"track":"drums","with":"bells"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.swapClips", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.swapClips", { notAParam: 1 }, -32602)));
});

describe("tracks.remove", () => {
  test("example: Remove the bells", () => withServer([], (s) => expectResult(s, "tracks.remove", {"track":"bells"}, {"removed":"bells"}, ["/removed"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.remove", {"track":"bells"}, "tracks.changed")));
  test("over OSC: Remove the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.remove", ["bells"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.remove", { notAParam: 1 }, -32602)));
});

describe("tracks.removeEmpty", () => {
  test("example: Only the drums have a clip", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "tracks.removeEmpty", {}, {"removed":["bells"]}, ["/removed"])));
  test("emits tracks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "tracks.removeEmpty", {}, "tracks.changed")));
  test("example: Nothing on the timeline yet", () => withServer([], (s) => expectError(s, "tracks.removeEmpty", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.removeEmpty", { notAParam: 1 }, -32602)));
});

describe("tracks.move", () => {
  test("example: Put the bells first", () => withServer([], (s) => expectResult(s, "tracks.move", {"track":"bells","index":0}, {"tracks":[{"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false},{"id":"drums","name":"drums","kind":"midi","clock":"a","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false}]}, ["/tracks/0/id"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.move", {"track":"bells","index":0}, "tracks.changed")));
  test("over OSC: Put the bells first", () => withServer([], (s) => expectOscAccepted(s, "tracks.move", ["bells",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.move", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.move", { notAParam: 1 }, -32602)));
});

describe("tracks.freeze", () => {
  test("example: Freeze the bells", () => withServer([], (s) => expectResult(s, "tracks.freeze", {"track":"bells","seconds":2}, {"track":"bells","rendering":true}, ["/track","/rendering"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.freeze", {"track":"bells","seconds":2}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.freeze", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.freeze", { notAParam: 1 }, -32602)));
});

describe("tracks.bounce", () => {
  test("example: Bounce the bells", () => withServer([], (s) => expectResult(s, "tracks.bounce", {"track":"bells","seconds":2}, {"track":"bells","rendering":true}, ["/track","/rendering"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.bounce", {"track":"bells","seconds":2}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.bounce", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.bounce", { notAParam: 1 }, -32602)));
});

describe("tracks.bounceRange", () => {
  test("example: Bounce the bells' first two seconds", () => withServer([], (s) => expectResult(s, "tracks.bounceRange", {"track":"bells","from":0,"to":2}, {"track":"bells","rendering":true}, ["/track","/rendering"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.bounceRange", {"track":"bells","from":0,"to":2}, "track.changed")));
  test("over OSC: Bounce the bells' first two seconds", () => withServer([], (s) => expectOscAccepted(s, "tracks.bounceRange", ["bells",0,2])));
  test("example: Keeping the source on the same track is refused", () => withServer([], (s) => expectError(s, "tracks.bounceRange", {"track":"bells","from":0,"to":2,"target":"same","source":"keep"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.bounceRange", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.bounceRange", { notAParam: 1 }, -32602)));
});

describe("tracks.unfreeze", () => {
  test("example: Unfreeze the bells", () => withServer([], (s) => expectResult(s, "tracks.unfreeze", {"track":"bells"}, {"track":"bells","frozen":false}, ["/frozen"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.unfreeze", {"track":"bells"}, "track.changed")));
  test("over OSC: Unfreeze the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.unfreeze", ["bells"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.unfreeze", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.unfreeze", { notAParam: 1 }, -32602)));
});

describe("tracks.update", () => {
  test("example: Mute the bells", () => withServer([], (s) => expectResult(s, "tracks.update", {"track":"bells","muted":true}, {"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":true,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/id","/muted"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.update", {"track":"bells","muted":true}, "track.changed")));
  test("over OSC: Mute the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.update", ["bells",null,null,true])));
  test("example: Swing the bells by sixteenths", () => withServer([], (s) => expectResult(s, "tracks.update", {"track":"bells","swing":0.333,"swingGrid":0.25}, {"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}],"swing":0.333,"swingGrid":0.25}, ["/id","/swing","/swingGrid"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.update", {"track":"bells","swing":0.333,"swingGrid":0.25}, "track.changed")));
  test("example: Give the bells a colour of their own", () => withServer([], (s) => expectResult(s, "tracks.update", {"track":"bells","colour":3}, {"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"colour":3,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/colour","/id"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.update", {"track":"bells","colour":3}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.update", { notAParam: 1 }, -32602)));
});

describe("tracks.spreadPans", () => {
  test("example: Two keyboards either side of the drums", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys"}}], (s) => expectResult(s, "tracks.spreadPans", {"width":0.5}, {"tracks":[{"id":"bells","pan":-0.5},{"id":"t3","pan":0.5}]}, ["/tracks"])));
  test("emits track.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys"}}], (s) => expectEvent(s, "tracks.spreadPans", {"width":0.5}, "track.changed")));
  test("example: Only the drums and one other track", () => withServer([], (s) => expectError(s, "tracks.spreadPans", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.spreadPans", { notAParam: 1 }, -32602)));
});

describe("tracks.instrumentsByName", () => {
  test("example: A track named Drums gets the Drum Machine", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Drums","clock":"a"}}], (s) => expectResult(s, "tracks.instrumentsByName", {"tracks":["t3"]}, {"tracks":[{"id":"t3","instrument":"Drum Machine","kind":"drums","path":""}]}, ["/tracks"])));
  test("emits slot.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Drums","clock":"a"}}], (s) => expectEvent(s, "tracks.instrumentsByName", {"tracks":["t3"]}, "slot.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.instrumentsByName", { notAParam: 1 }, -32602)));
});

describe("tracks.effectsByName", () => {
  test("example: A track whose name says nothing stays dry", () => withServer([{"method":"tracks.update","params":{"track":"drums","name":"Sketch"}}], (s) => expectResult(s, "tracks.effectsByName", {"tracks":["drums"]}, {"tracks":[]}, ["/tracks"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.effectsByName", { notAParam: 1 }, -32602)));
});

describe("tracks.roughLevels", () => {
  test("example: The keys step back behind the drums", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":72,"velocity":0.8}]}}], (s) => expectResult(s, "tracks.roughLevels", {}, {"tracks":[{"gain":0.5,"id":"bells","role":"support"}]}, ["/tracks"])));
  test("emits track.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":72,"velocity":0.8}]}}], (s) => expectEvent(s, "tracks.roughLevels", {}, "track.changed")));
  test("example: With clips on fewer than two tracks it is refused", () => withServer([], (s) => expectError(s, "tracks.roughLevels", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.roughLevels", { notAParam: 1 }, -32602)));
});

describe("tracks.levelByListening", () => {
  test("example: A listen begins", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":72,"velocity":0.8}]}}], (s) => expectResult(s, "tracks.levelByListening", {}, {"running":true,"finished":false,"progress":0,"error":"","tracks":[]}, ["/running","/finished"])));
  test("emits tracks.listening", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":72,"velocity":0.8}]}}], (s) => expectEvent(s, "tracks.levelByListening", {}, "tracks.listening")));
  test("example: With clips on fewer than two tracks it is refused", () => withServer([], (s) => expectError(s, "tracks.levelByListening", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.levelByListening", { notAParam: 1 }, -32602)));
});

describe("tracks.listening", () => {
  test("example: No listen yet", () => withServer([], (s) => expectResult(s, "tracks.listening", {}, {"running":false,"finished":false,"progress":0,"error":"","tracks":[]}, ["/running"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.listening", { notAParam: 1 }, -32602)));
});

describe("tracks.setInput", () => {
  test("example: Record from input 1", () => withServer([], (s) => expectResult(s, "tracks.setInput", {"track":"drums","left":0}, {"id":"drums","name":"drums","kind":"midi","clock":"a","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"monitor":"auto","input":{"left":0,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"click","loaded":"click","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/input"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.setInput", {"track":"drums","left":0}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.setInput", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.setInput", { notAParam: 1 }, -32602)));
});

describe("slots.set", () => {
  test("example: Put the synth on the drums", () => withServer([], (s) => expectResult(s, "slots.set", {"track":"drums","slot":0,"kind":"builtin","name":"synth"}, {"index":0,"kind":"builtin","name":"synth","loaded":"","loading":true,"error":"","bypassedForCpu":false}, ["/index","/kind","/name"])));
  test("emits slot.changed", () => withServer([], (s) => expectEvent(s, "slots.set", {"track":"drums","slot":0,"kind":"builtin","name":"synth"}, "slot.changed")));
  test("over OSC: Put the synth on the drums", () => withServer([], (s) => expectOscAccepted(s, "slots.set", ["drums",0,"builtin","synth"])));
  test("example: Put a WebAssembly effect on the bells", () => withServer([], (s) => expectResult(s, "slots.set", {"track":"bells","slot":1,"kind":"wasm","path":"{repo}/modules/wasm/gain.wasm"}, {"index":1,"kind":"wasm","name":"","loaded":"","loading":true,"error":"","bypassedForCpu":false}, ["/index","/kind"])));
  test("emits slot.changed", () => withServer([], (s) => expectEvent(s, "slots.set", {"track":"bells","slot":1,"kind":"wasm","path":"{repo}/modules/wasm/gain.wasm"}, "slot.changed")));
  test("example: Play a sample on the bells", () => withServer([], (s) => expectResult(s, "slots.set", {"track":"bells","slot":0,"kind":"builtin","name":"sampler","path":"{repo}/modules/samples/bell-c4.wav"}, {"index":0,"kind":"builtin","name":"sampler","loaded":"","loading":true,"error":"","bypassedForCpu":false}, ["/index","/kind","/name"])));
  test("emits slot.changed", () => withServer([], (s) => expectEvent(s, "slots.set", {"track":"bells","slot":0,"kind":"builtin","name":"sampler","path":"{repo}/modules/samples/bell-c4.wav"}, "slot.changed")));
  test("example: Put the looper after the synth on the drums", () => withServer([], (s) => expectResult(s, "slots.set", {"track":"drums","slot":1,"kind":"builtin","name":"looper"}, {"index":1,"kind":"builtin","name":"looper","loaded":"","loading":true,"error":"","bypassedForCpu":false}, ["/index","/kind","/name"])));
  test("emits slot.changed", () => withServer([], (s) => expectEvent(s, "slots.set", {"track":"drums","slot":1,"kind":"builtin","name":"looper"}, "slot.changed")));
  test("over OSC: Put the looper after the synth on the drums", () => withServer([], (s) => expectOscAccepted(s, "slots.set", ["drums",1,"builtin","looper"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "slots.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "slots.set", { notAParam: 1 }, -32602)));
});

describe("clips.addMidi", () => {
  test("example: A one-bar clip with middle C", () => withServer([], (s) => expectResult(s, "clips.addMidi", {"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]}, {"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]}, ["/type","/start","/length","/notes"])));
  test("emits clips.changed", () => withServer([], (s) => expectEvent(s, "clips.addMidi", {"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.addMidi", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.addMidi", { notAParam: 1 }, -32602)));
});

describe("clips.addAudio", () => {
  test("example: A missing file is refused", () => withServer([], (s) => expectError(s, "clips.addAudio", {"track":"drums","file":"/no/such/file.wav","start":0}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.addAudio", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.addAudio", { notAParam: 1 }, -32602)));
});

describe("clips.setNotes", () => {
  test("example: Two notes", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.setNotes", {"track":"drums","clip":"c1","notes":[{"start":0,"length":1,"pitch":62,"velocity":0.9},{"start":2,"length":1,"pitch":65,"velocity":0.7}]}, {"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":62,"velocity":0.9},{"start":2,"length":1,"pitch":65,"velocity":0.7}]}, ["/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.setNotes", {"track":"drums","clip":"c1","notes":[{"start":0,"length":1,"pitch":62,"velocity":0.9},{"start":2,"length":1,"pitch":65,"velocity":0.7}]}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setNotes", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setNotes", { notAParam: 1 }, -32602)));
});

describe("clips.quantize", () => {
  test("example: Sixteenths", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0.06,"length":0.5,"pitch":36,"velocity":0.9},{"start":1.04,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectResult(s, "clips.quantize", {"track":"drums","clip":"c1","grid":0.25}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.9},{"start":1,"length":0.5,"pitch":38,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0.06,"length":0.5,"pitch":36,"velocity":0.9},{"start":1.04,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.quantize", {"track":"drums","clip":"c1","grid":0.25}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.quantize", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.quantize", { notAParam: 1 }, -32602)));
});

describe("clips.glide", () => {
  test("example: Join a three-note line", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectResult(s, "clips.glide", {"track":"drums","clip":"c1"}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8,"expression":[{"at":0.75,"type":"bend","value":0},{"at":1,"type":"bend","value":4}]},{"start":1,"length":1,"pitch":64,"velocity":0.8,"expression":[{"at":0.75,"type":"bend","value":0},{"at":1,"type":"bend","value":-2}]},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.glide", {"track":"drums","clip":"c1"}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.glide", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.glide", { notAParam: 1 }, -32602)));
});

describe("clips.legato", () => {
  test("example: Close the gaps in a line", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.25,"pitch":60,"velocity":0.8},{"start":1,"length":0.25,"pitch":64,"velocity":0.8},{"start":2.5,"length":0.25,"pitch":62,"velocity":0.8}]}}], (s) => expectResult(s, "clips.legato", {"track":"drums","clip":"c1"}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1.5,"pitch":64,"velocity":0.8},{"start":2.5,"length":0.25,"pitch":62,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.25,"pitch":60,"velocity":0.8},{"start":1,"length":0.25,"pitch":64,"velocity":0.8},{"start":2.5,"length":0.25,"pitch":62,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.legato", {"track":"drums","clip":"c1"}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.legato", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.legato", { notAParam: 1 }, -32602)));
});

describe("clips.fromChords", () => {
  test("example: A bass line under two bars of chords", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectResult(s, "clips.fromChords", {"track":"drums","part":"bass"}, {"id":"c1","type":"midi","name":"Bass line","start":0,"length":8,"notes":[{"start":0,"length":3.9375,"pitch":36,"velocity":0.8},{"start":4,"length":3.9375,"pitch":33,"velocity":0.8}]}, ["/type","/name","/start","/length","/notes/0/pitch","/notes/1/pitch","/notes/1/start"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectEvent(s, "clips.fromChords", {"track":"drums","part":"bass"}, "clips.changed")));
  test("example: A clock with no chords", () => withServer([], (s) => expectError(s, "clips.fromChords", {"track":"drums"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.fromChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.fromChords", { notAParam: 1 }, -32602)));
});

describe("clips.partsFromChords", () => {
  test("example: A beat under two bars of chords", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectResult(s, "clips.partsFromChords", {"clock":"a"}, {"clock":"a","clips":[{"track":"drums","part":"beat","clip":{"id":"c1","type":"midi","name":"Backbeat","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}}]}, ["/clock","/clips/0/track","/clips/0/part","/clips/0/clip/start","/clips/0/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectEvent(s, "clips.partsFromChords", {"clock":"a"}, "clips.changed")));
  test("example: A clock with no chords", () => withServer([], (s) => expectError(s, "clips.partsFromChords", {"clock":"a"}, 1004)));
  test("example: The same chords as a disco track", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectResult(s, "clips.partsFromChords", {"clock":"a","style":"disco"}, {"clips":[{"clip":{"id":"c1","lane":0,"length":8,"loop":4,"muted":false,"name":"Disco","notes":[{"length":1,"pitch":36,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0,"velocity":0.8},{"length":0.5,"pitch":46,"start":0.5,"velocity":0.8},{"length":1,"pitch":36,"start":1,"velocity":0.8},{"length":1,"pitch":38,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1,"velocity":0.8},{"length":0.5,"pitch":46,"start":1.5,"velocity":0.8},{"length":1,"pitch":36,"start":2,"velocity":0.8},{"length":0.5,"pitch":42,"start":2,"velocity":0.8},{"length":0.5,"pitch":46,"start":2.5,"velocity":0.8},{"length":1,"pitch":36,"start":3,"velocity":0.8},{"length":1,"pitch":38,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3,"velocity":0.8},{"length":0.5,"pitch":46,"start":3.5,"velocity":0.8}],"pattern":{"cycle":4,"text":"bd*4, ~ sn ~ sn, [hh oh]*4"},"start":0,"type":"midi"},"part":"beat","track":"drums"}],"clock":"a"}, ["/clock","/clips/0/track","/clips/0/part","/clips/0/clip/start","/clips/0/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am"}}], (s) => expectEvent(s, "clips.partsFromChords", {"clock":"a","style":"disco"}, "clips.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.partsFromChords", { notAParam: 1 }, -32602)));
});

describe("clips.addEnding", () => {
  test("example: A last kick and a held C chord after two bars", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"tracks.add","params":{"kind":"midi","name":"Keys"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectResult(s, "clips.addEnding", {"clock":"a"}, {"clock":"a","from":8,"clips":[{"track":"drums","part":"hit","clip":{"id":"c3","type":"midi","name":"Ending","start":8,"length":4,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}},{"track":"t3","part":"chord","clip":{"id":"c4","type":"midi","name":"Ending","start":8,"length":8,"notes":[{"start":0,"length":7.9375,"pitch":55,"velocity":0.7}]}}]}, ["/clock","/from","/clips/0/track","/clips/0/part","/clips/0/clip/length","/clips/1/track","/clips/1/part","/clips/1/clip/start","/clips/1/clip/length","/clips/1/clip/name"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"tracks.add","params":{"kind":"midi","name":"Keys"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.addEnding", {"clock":"a"}, "clips.changed")));
  test("example: Nothing to end", () => withServer([], (s) => expectError(s, "clips.addEnding", {"clock":"a"}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.addEnding", { notAParam: 1 }, -32602)));
});

describe("clips.addCountIn", () => {
  test("example: A bar of clicks before the song", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}}], (s) => expectResult(s, "clips.addCountIn", {"clock":"a"}, {"clip":{"id":"c2","lane":0,"length":4,"loop":4,"muted":false,"name":"Count-in","notes":[{"length":1,"pitch":37,"start":0,"velocity":0.8},{"length":1,"pitch":37,"start":1,"velocity":0.8},{"length":1,"pitch":37,"start":2,"velocity":0.8},{"length":1,"pitch":37,"start":3,"velocity":0.8}],"pattern":{"cycle":4,"text":"rim*4"},"start":0,"type":"midi"},"clock":"a","track":"drums"}, ["/clock","/track","/clip/name","/clip/start","/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.addCountIn", {"clock":"a"}, "clips.changed")));
  test("example: An unknown clock is not found", () => withServer([], (s) => expectError(s, "clips.addCountIn", {"clock":"nothing"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.addCountIn", { notAParam: 1 }, -32602)));
});

describe("clips.transpose", () => {
  test("example: Up an octave", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.transpose", {"track":"drums","clip":"c1","steps":12}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":72,"velocity":0.8},{"start":1,"length":1,"pitch":76,"velocity":0.8},{"start":2,"length":2,"pitch":79,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.transpose", {"track":"drums","clip":"c1","steps":12}, "clips.changed")));
  test("example: Up a third in C major", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.transpose", {"track":"drums","clip":"c1","steps":2,"inKey":true}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":64,"velocity":0.8},{"start":1,"length":1,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":71,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.transpose", {"track":"drums","clip":"c1","steps":2,"inKey":true}, "clips.changed")));
  test("example: Only the first note, down a semitone", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.transpose", {"track":"drums","clip":"c1","steps":-1,"notes":[0]}, {"changed":1,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":59,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.transpose", {"track":"drums","clip":"c1","steps":-1,"notes":[0]}, "clips.changed")));
  test("example: In key on a clock with no key", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectError(s, "clips.transpose", {"track":"drums","clip":"c1","steps":1,"inKey":true}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.transpose", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.transpose", { notAParam: 1 }, -32602)));
});

describe("clips.mirror", () => {
  test("example: Backwards", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.mirror", {"track":"drums","clip":"c1","axis":"time"}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":3,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":1,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.mirror", {"track":"drums","clip":"c1","axis":"time"}, "clips.changed")));
  test("example: Upside down", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.mirror", {"track":"drums","clip":"c1","axis":"pitch"}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":67,"velocity":0.8},{"start":1,"length":1,"pitch":63,"velocity":0.8},{"start":2,"length":2,"pitch":60,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.mirror", {"track":"drums","clip":"c1","axis":"pitch"}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.mirror", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.mirror", { notAParam: 1 }, -32602)));
});

describe("clips.divideNotes", () => {
  test("example: The second note into four", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.divideNotes", {"track":"drums","clip":"c1","parts":4,"notes":[1]}, {"divided":1,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":67,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":67,"velocity":0.8},{"start":3,"length":0.5,"pitch":67,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":67,"velocity":0.8}]}}, ["/divided","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.divideNotes", {"track":"drums","clip":"c1","parts":4,"notes":[1]}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.divideNotes", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.divideNotes", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.divideNotes", { notAParam: 1 }, -32602)));
});

describe("clips.joinNotes", () => {
  test("example: Two touching notes become one", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.joinNotes", {"track":"drums","clip":"c1"}, {"joined":1,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}, ["/joined","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.joinNotes", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.joinNotes", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.joinNotes", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.joinNotes", { notAParam: 1 }, -32602)));
});

describe("clips.keepLine", () => {
  test("example: The melody over two chords", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8},{"start":2,"length":2,"pitch":69,"velocity":0.8}]}}], (s) => expectResult(s, "clips.keepLine", {"track":"drums","clip":"c1"}, {"removed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":69,"velocity":0.8}]}}, ["/removed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8},{"start":2,"length":2,"pitch":69,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.keepLine", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.keepLine", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.keepLine", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.keepLine", { notAParam: 1 }, -32602)));
});

describe("clips.thin", () => {
  test("example: Eighths become quarters", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":42,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":42,"velocity":0.8},{"start":1,"length":0.5,"pitch":42,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":42,"velocity":0.8}]}}], (s) => expectResult(s, "clips.thin", {"track":"drums","clip":"c1"}, {"removed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":42,"velocity":0.8},{"start":1,"length":0.5,"pitch":42,"velocity":0.8}]}}, ["/removed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":42,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":42,"velocity":0.8},{"start":1,"length":0.5,"pitch":42,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":42,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.thin", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.thin", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.thin", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.thin", { notAParam: 1 }, -32602)));
});

describe("clips.foldNotes", () => {
  test("example: A line that wanders comes into the bass register", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8},{"start":1,"length":1,"pitch":48,"velocity":0.8},{"start":2,"length":1,"pitch":26,"velocity":0.8},{"start":3,"length":1,"pitch":55,"velocity":0.8}]}}], (s) => expectResult(s, "clips.foldNotes", {"track":"drums","clip":"c1","low":28,"high":43}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8},{"start":1,"length":1,"pitch":36,"velocity":0.8},{"start":2,"length":1,"pitch":38,"velocity":0.8},{"start":3,"length":1,"pitch":43,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8},{"start":1,"length":1,"pitch":48,"velocity":0.8},{"start":2,"length":1,"pitch":26,"velocity":0.8},{"start":3,"length":1,"pitch":55,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.foldNotes", {"track":"drums","clip":"c1","low":28,"high":43}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.foldNotes", {"track":"drums","clip":"nope","low":28,"high":43}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.foldNotes", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.foldNotes", { notAParam: 1 }, -32602)));
});

describe("clips.applyRhythm", () => {
  test("example: A held third played where the other clip's kick falls", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":60,"velocity":0.8},{"start":0,"length":4,"pitch":64,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":2,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.9},{"start":1.5,"length":0.5,"pitch":36,"velocity":0.9}]}}], (s) => expectResult(s, "clips.applyRhythm", {"track":"drums","clip":"c1","rhythm":{"track":"bells","clip":"c2"}}, {"notes":8,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.9},{"start":0,"length":0.5,"pitch":64,"velocity":0.9},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.9},{"start":1.5,"length":0.5,"pitch":64,"velocity":0.9},{"start":2,"length":0.5,"pitch":60,"velocity":0.9},{"start":2,"length":0.5,"pitch":64,"velocity":0.9},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.9},{"start":3.5,"length":0.5,"pitch":64,"velocity":0.9}]}}, ["/notes","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":60,"velocity":0.8},{"start":0,"length":4,"pitch":64,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":2,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.9},{"start":1.5,"length":0.5,"pitch":36,"velocity":0.9}]}}], (s) => expectEvent(s, "clips.applyRhythm", {"track":"drums","clip":"c1","rhythm":{"track":"bells","clip":"c2"}}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.applyRhythm", {"track":"drums","clip":"nope","rhythm":{"track":"drums","clip":"nope"}}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.applyRhythm", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.applyRhythm", { notAParam: 1 }, -32602)));
});

describe("clips.describe", () => {
  test("example: A tune with a bass note under it", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":57},{"start":2,"length":1,"pitch":59},{"start":3,"length":1,"pitch":60},{"start":4,"length":1,"pitch":62},{"start":5,"length":1,"pitch":64},{"start":6,"length":0.5,"pitch":65},{"start":6.5,"length":0.5,"pitch":67},{"start":7,"length":1,"pitch":69},{"start":0,"length":4,"pitch":52},{"start":4,"length":4,"pitch":45}]}}], (s) => expectResult(s, "clips.describe", {"track":"drums","clip":"c1"}, {"bars":2,"chords":[],"drums":false,"grid":0.5,"high":69,"key":"A minor","low":45,"notes":10,"outsideKey":null,"text":"drums: 10 notes over 2 bars, A2 to A4, up to 2 at once, starting on eighths. Its notes point to A minor.","voices":2}, [])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.describe", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.describe", { notAParam: 1 }, -32602)));
});

describe("clips.rotate", () => {
  test("example: A pattern turned one quarter later", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.8},{"start":3,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectResult(s, "clips.rotate", {"track":"drums","clip":"c1","by":1}, {"moved":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":1,"length":0.5,"pitch":36,"velocity":0.8},{"start":0,"length":0.5,"pitch":38,"velocity":0.8}]}}, ["/moved","/clip/notes/0/start","/clip/notes/1/start"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.8},{"start":3,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.rotate", {"track":"drums","clip":"c1","by":1}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.rotate", {"track":"drums","clip":"nope","by":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.rotate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.rotate", { notAParam: 1 }, -32602)));
});

describe("clips.fitToChords", () => {
  test("example: A line over C then F", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C F"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":62,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":4,"length":1,"pitch":64,"velocity":0.8},{"start":5,"length":1,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.fitToChords", {"track":"drums","clip":"c1"}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":4,"length":1,"pitch":65,"velocity":0.8},{"start":5,"length":1,"pitch":65,"velocity":0.8}]}}, ["/changed","/clip/notes/0/pitch","/clip/notes/2/pitch","/clip/notes/3/pitch"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C F"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":62,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":4,"length":1,"pitch":64,"velocity":0.8},{"start":5,"length":1,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.fitToChords", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.fitToChords", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.fitToChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.fitToChords", { notAParam: 1 }, -32602)));
});

describe("clips.turnChords", () => {
  test("example: C major to its first inversion; the single note stays", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectResult(s, "clips.turnChords", {"track":"drums","clip":"c1"}, {"changed":1,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":72,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}, ["/changed","/clip/notes/0/pitch","/clip/notes/1/pitch","/clip/notes/3/pitch"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.turnChords", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.turnChords", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.turnChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.turnChords", { notAParam: 1 }, -32602)));
});

describe("clips.arpeggiate", () => {
  test("example: C major as eighth notes going up; the single note stays", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectResult(s, "clips.arpeggiate", {"track":"drums","clip":"c1"}, {"changed":1,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":2,"length":2,"pitch":62,"velocity":0.8},{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":64,"velocity":0.8},{"start":1,"length":0.5,"pitch":67,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8}]}}, ["/changed","/clip/notes/0/pitch","/clip/notes/2/pitch","/clip/notes/2/start","/clip/notes/4/pitch","/clip/notes/4/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.arpeggiate", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.arpeggiate", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.arpeggiate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.arpeggiate", { notAParam: 1 }, -32602)));
});

describe("clips.harmonize", () => {
  test("example: A melody doubled an octave above", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectResult(s, "clips.harmonize", {"track":"drums","clip":"c1","interval":"octaveAbove"}, {"added":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8},{"start":0,"length":2,"pitch":72,"velocity":0.68},{"start":2,"length":2,"pitch":74,"velocity":0.68}]}}, ["/added","/clip/notes/2/pitch","/clip/notes/3/pitch"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":62,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.harmonize", {"track":"drums","clip":"c1","interval":"octaveAbove"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.harmonize", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.harmonize", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.harmonize", { notAParam: 1 }, -32602)));
});

describe("clips.echo", () => {
  test("example: A note with two echoes a quarter apart", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]}}], (s) => expectResult(s, "clips.echo", {"track":"drums","clip":"c1","step":1,"repeats":2,"decay":0.5}, {"added":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.4},{"start":2,"length":0.5,"pitch":60,"velocity":0.2}]}}, ["/added","/clip/notes/1/start","/clip/notes/2/start"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.echo", {"track":"drums","clip":"c1","step":1,"repeats":2,"decay":0.5}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.echo", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.echo", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.echo", { notAParam: 1 }, -32602)));
});

describe("clips.setNoteLengths", () => {
  test("example: Staccato", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.setNoteLengths", {"track":"drums","clip":"c1","scale":0.5}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":1,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.setNoteLengths", {"track":"drums","clip":"c1","scale":0.5}, "clips.changed")));
  test("example: Neither scale nor length is refused", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectError(s, "clips.setNoteLengths", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setNoteLengths", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setNoteLengths", { notAParam: 1 }, -32602)));
});

describe("clips.setVelocities", () => {
  test("example: Half as hard", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.setVelocities", {"track":"drums","clip":"c1","scale":0.5}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.4},{"start":1,"length":1,"pitch":64,"velocity":0.4},{"start":2,"length":2,"pitch":67,"velocity":0.4}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.setVelocities", {"track":"drums","clip":"c1","scale":0.5}, "clips.changed")));
  test("example: A crescendo", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.setVelocities", {"track":"drums","clip":"c1","from":0.2,"to":1}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.2},{"start":1,"length":1,"pitch":64,"velocity":0.6},{"start":2,"length":2,"pitch":67,"velocity":1}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.setVelocities", {"track":"drums","clip":"c1","from":0.2,"to":1}, "clips.changed")));
  test("example: Half a ramp", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectError(s, "clips.setVelocities", {"track":"drums","clip":"c1","from":0.2}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setVelocities", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setVelocities", { notAParam: 1 }, -32602)));
});

describe("clips.scaleNotes", () => {
  test("example: Half speed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":2}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":8,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":2,"length":2,"pitch":64,"velocity":0.8},{"start":4,"length":4,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes","/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":2}, "clips.changed")));
  test("example: Double speed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":0.5}, {"changed":3,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":2,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":64,"velocity":0.8},{"start":1,"length":1,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes","/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":0.5}, "clips.changed")));
  test("example: Stretch the last two notes", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":2,"notes":[1,2]}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":7,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":2,"pitch":64,"velocity":0.8},{"start":3,"length":4,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes","/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":64,"velocity":0.8},{"start":2,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.scaleNotes", {"track":"drums","clip":"c1","factor":2,"notes":[1,2]}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.scaleNotes", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.scaleNotes", { notAParam: 1 }, -32602)));
});

describe("clips.double", () => {
  test("example: One bar becomes two", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":3,"length":1,"pitch":64,"velocity":0.8}]}}], (s) => expectResult(s, "clips.double", {"track":"drums","clip":"c1"}, {"added":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":3,"length":1,"pitch":64,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8},{"start":7,"length":1,"pitch":64,"velocity":0.8}]}}, ["/added","/clip/notes","/clip/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":3,"length":1,"pitch":64,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.double", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.double", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.double", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.double", { notAParam: 1 }, -32602)));
});

describe("clips.humanize", () => {
  test("example: Loosen two hits", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.9},{"start":1,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectResult(s, "clips.humanize", {"track":"drums","clip":"c1","seed":7}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0.01,"length":0.5,"pitch":36,"velocity":0.85},{"start":1.01,"length":0.5,"pitch":38,"velocity":0.82}]}}, ["/changed"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36,"velocity":0.9},{"start":1,"length":0.5,"pitch":38,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.humanize", {"track":"drums","clip":"c1","seed":7}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.humanize", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.humanize", { notAParam: 1 }, -32602)));
});

describe("clips.strum", () => {
  test("example: Strum a C major chord", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectResult(s, "clips.strum", {"track":"drums","clip":"c1"}, {"changed":2,"clip":{"id":"c1","type":"midi","name":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0.0625,"length":1.9375,"pitch":64,"velocity":0.8},{"start":0.125,"length":1.875,"pitch":67,"velocity":0.8}]}}, ["/changed","/clip/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":2,"pitch":60,"velocity":0.8},{"start":0,"length":2,"pitch":64,"velocity":0.8},{"start":0,"length":2,"pitch":67,"velocity":0.8}]}}], (s) => expectEvent(s, "clips.strum", {"track":"drums","clip":"c1"}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.strum", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.strum", { notAParam: 1 }, -32602)));
});

describe("clips.move", () => {
  test("example: Move to bar 2", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.move", {"track":"drums","clip":"c1","start":4}, {"id":"c1","type":"midi","name":"","start":4,"length":4,"notes":[]}, ["/start"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.move", {"track":"drums","clip":"c1","start":4}, "clips.changed")));
  test("over OSC: Move to bar 2", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectOscAccepted(s, "clips.move", ["drums","c1",4])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.move", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.move", { notAParam: 1 }, -32602)));
});

describe("clips.setLength", () => {
  test("example: Make it two bars", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.setLength", {"track":"drums","clip":"c1","length":8}, {"id":"c1","type":"midi","name":"","start":0,"length":8,"notes":[]}, ["/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.setLength", {"track":"drums","clip":"c1","length":8}, "clips.changed")));
  test("over OSC: Make it two bars", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectOscAccepted(s, "clips.setLength", ["drums","c1",8])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setLength", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setLength", { notAParam: 1 }, -32602)));
});

describe("clips.remove", () => {
  test("example: Remove clip c1", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.remove", {"track":"drums","clip":"c1"}, {"removed":"c1"}, ["/removed"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.remove", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("over OSC: Remove clip c1", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectOscAccepted(s, "clips.remove", ["drums","c1"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.remove", { notAParam: 1 }, -32602)));
});

describe("mixer.get", () => {
  test("example: The default mix", () => withServer([], (s) => expectResult(s, "mixer.get", {}, {"latency":0,"mixTarget":"out:1-2","buses":[{"id":"main","name":"Main","output":"out:1-2","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}]}],"groups":[{"id":"main","name":"Main","kind":"sum","link":false,"members":["drums","bells"],"output":"out:1-2","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}]}, ["/latency","/buses/0/id","/mixTarget","/groups/0/output"])));
  test("over OSC: The default mix", () => withServer([], (s) => expectOscAccepted(s, "mixer.get", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.get", { notAParam: 1 }, -32602)));
});

describe("mixer.addBus", () => {
  test("example: Add a reverb bus", () => withServer([], (s) => expectResult(s, "mixer.addBus", {"name":"Reverb"}, {"id":"g1","name":"Reverb","output":"main","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}]}, ["/id","/name"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.addBus", {"name":"Reverb"}, "mixer.changed")));
  test("over OSC: Add a reverb bus", () => withServer([], (s) => expectOscAccepted(s, "mixer.addBus", ["Reverb"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.addBus", { notAParam: 1 }, -32602)));
});

describe("mixer.removeBus", () => {
  test("example: Remove a bus", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectResult(s, "mixer.removeBus", {"bus":"g1"}, {"latency":0,"mixTarget":"out:1-2","buses":[{"id":"main","name":"Main","output":"out:1-2","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}]}],"groups":[{"id":"main","name":"Main","kind":"sum","link":false,"members":["drums","bells"],"output":"out:1-2","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}]}, ["/buses/0/id"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectEvent(s, "mixer.removeBus", {"bus":"g1"}, "mixer.changed")));
  test("over OSC: Remove a bus", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectOscAccepted(s, "mixer.removeBus", ["g1"])));
  test("example: An unknown group", () => withServer([], (s) => expectError(s, "mixer.removeBus", {"bus":"g9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.removeBus", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.removeBus", { notAParam: 1 }, -32602)));
});

describe("mixer.updateBus", () => {
  test("example: Turn the main group down (\"master\" still names it)", () => withServer([], (s) => expectResult(s, "mixer.updateBus", {"bus":"master","gain":0.5}, {"id":"main","name":"Main","gain":0.5,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}],"output":"out:1-2"}, ["/id","/gain"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.updateBus", {"bus":"master","gain":0.5}, "mixer.changed")));
  test("over OSC: Turn the main group down (\"master\" still names it)", () => withServer([], (s) => expectOscAccepted(s, "mixer.updateBus", ["master",0.5])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.updateBus", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.updateBus", { notAParam: 1 }, -32602)));
});

describe("mixer.setBusSlot", () => {
  test("example: Empty a slot", () => withServer([], (s) => expectResult(s, "mixer.setBusSlot", {"bus":"master","slot":0,"kind":""}, {"id":"main","name":"Main","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}],"output":"out:1-2"}, ["/id","/slots/0/kind"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setBusSlot", {"bus":"master","slot":0,"kind":""}, "mixer.changed")));
  test("over OSC: Empty a slot", () => withServer([], (s) => expectOscAccepted(s, "mixer.setBusSlot", ["master",0,""])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setBusSlot", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setBusSlot", { notAParam: 1 }, -32602)));
});

describe("mixer.strip", () => {
  test("example: A track's routing", () => withServer([], (s) => expectResult(s, "mixer.strip", {"strip":"drums"}, {"strip":"drums","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0}, ["/strip","/output"])));
  test("over OSC: A track's routing", () => withServer([], (s) => expectOscAccepted(s, "mixer.strip", ["drums"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.strip", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.strip", { notAParam: 1 }, -32602)));
});

describe("mixer.setOutput", () => {
  test("example: Route the drums to a bus", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectResult(s, "mixer.setOutput", {"track":"drums","bus":"g1"}, {"strip":"drums","output":"g1","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,false,false,false,false],"slotMix":[1,1,1,1,1]}, ["/output"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectEvent(s, "mixer.setOutput", {"track":"drums","bus":"g1"}, "mixer.changed")));
  test("over OSC: Route the drums to a bus", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectOscAccepted(s, "mixer.setOutput", ["drums","g1"])));
  test("example: A click on its own outputs", () => withServer([], (s) => expectResult(s, "mixer.setOutput", {"track":"bells","bus":"out:3-4"}, {"strip":"bells","output":"out:3-4","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,false,false,false,false],"slotMix":[1,1,1,1,1]}, ["/output"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setOutput", {"track":"bells","bus":"out:3-4"}, "mixer.changed")));
  test("over OSC: A click on its own outputs", () => withServer([], (s) => expectOscAccepted(s, "mixer.setOutput", ["bells","out:3-4"])));
  test("example: A group cannot go into itself", () => withServer([], (s) => expectError(s, "mixer.setOutput", {"track":"main","bus":"main"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setOutput", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setOutput", { notAParam: 1 }, -32602)));
});

describe("mixer.setMixTarget", () => {
  test("example: Measure outputs 3-4", () => withServer([], (s) => expectResult(s, "mixer.setMixTarget", {"output":"out:3-4"}, {"latency":0,"mixTarget":"out:3-4","buses":[{"id":"main","name":"Main","output":"out:1-2","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}]}],"groups":[{"id":"main","name":"Main","kind":"sum","link":false,"members":["drums","bells"],"output":"out:1-2","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}]}, ["/mixTarget"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setMixTarget", {"output":"out:3-4"}, "mixer.changed")));
  test("over OSC: Measure outputs 3-4", () => withServer([], (s) => expectOscAccepted(s, "mixer.setMixTarget", ["out:3-4"])));
  test("example: Only output pairs", () => withServer([], (s) => expectError(s, "mixer.setMixTarget", {"output":"out:2-3"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setMixTarget", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setMixTarget", { notAParam: 1 }, -32602)));
});

describe("mixer.setSend", () => {
  test("example: Send the bells to the reverb", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectResult(s, "mixer.setSend", {"track":"bells","index":0,"bus":"g1","level":0.5}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"g1","level":0.5,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0}, ["/sends/0/bus","/sends/0/level"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectEvent(s, "mixer.setSend", {"track":"bells","index":0,"bus":"g1","level":0.5}, "mixer.changed")));
  test("over OSC: Send the bells to the reverb", () => withServer([{"method":"mixer.addBus","params":{"name":"Reverb"}}], (s) => expectOscAccepted(s, "mixer.setSend", ["bells",0,"g1",0.5])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setSend", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setSend", { notAParam: 1 }, -32602)));
});

describe("mixer.setAutomation", () => {
  test("example: Fade the drums in over a bar", () => withServer([], (s) => expectResult(s, "mixer.setAutomation", {"strip":"drums","target":"gain","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}]}, {"strip":"drums","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[{"target":"gain","points":[{"quarter":0,"value":0,"step":false},{"quarter":4,"value":1,"step":false}]}],"latency":0}, ["/automation/0/target","/automation/0/points/1/value"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setAutomation", {"strip":"drums","target":"gain","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}]}, "mixer.changed")));
  test("example: A send that does not exist on a bus is refused", () => withServer([], (s) => expectError(s, "mixer.setAutomation", {"strip":"master","target":"send:0","points":[{"quarter":0,"value":1}]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomation", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomation", { notAParam: 1 }, -32602)));
});

describe("mixer.setAutomationEnabled", () => {
  test("example: Ignore the drums' automation", () => withServer([], (s) => expectResult(s, "mixer.setAutomationEnabled", {"strip":"drums","enabled":false}, {"strip":"drums","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":false,"automation":[],"latency":0}, ["/automationEnabled"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setAutomationEnabled", {"strip":"drums","enabled":false}, "mixer.changed")));
  test("over OSC: Ignore the drums' automation", () => withServer([], (s) => expectOscAccepted(s, "mixer.setAutomationEnabled", ["drums",false])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationEnabled", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationEnabled", { notAParam: 1 }, -32602)));
});

describe("mixer.parameters", () => {
  test("example: The bells' synth parameters", () => withServer([], (s) => expectResult(s, "mixer.parameters", {"strip":"bells","slot":0}, {"parameters":[{"slot":0,"id":"tone","name":"Tone","min":0,"max":1,"default":0.25,"value":0.25},{"slot":0,"id":"release","name":"Release","min":0.01,"max":2,"default":0.12,"value":0.12,"unit":"s","mid":0.15}]}, ["/parameters/0/id"])));
  test("over OSC: The bells' synth parameters", () => withServer([], (s) => expectOscAccepted(s, "mixer.parameters", ["bells",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.parameters", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.parameters", { notAParam: 1 }, -32602)));
});

describe("mixer.readouts", () => {
  test("example: The bells' synth shows nothing", () => withServer([], (s) => expectResult(s, "mixer.readouts", {"strip":"bells","slot":0}, {"readouts":[]}, ["/readouts"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.readouts", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.readouts", { notAParam: 1 }, -32602)));
});

describe("mixer.setParameter", () => {
  test("example: Brighten the bells", () => withServer([], (s) => expectResult(s, "mixer.setParameter", {"strip":"bells","slot":0,"id":"tone","value":0.8}, {"slot":0,"id":"tone","name":"Tone","min":0,"max":1,"default":0.25,"value":0.8}, ["/id","/value"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setParameter", {"strip":"bells","slot":0,"id":"tone","value":0.8}, "mixer.changed")));
  test("over OSC: Brighten the bells", () => withServer([], (s) => expectOscAccepted(s, "mixer.setParameter", ["bells",0,"tone",0.8])));
  test("example: An unknown parameter is not found", () => withServer([], (s) => expectError(s, "mixer.setParameter", {"strip":"bells","slot":0,"id":"nope","value":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setParameter", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setParameter", { notAParam: 1 }, -32602)));
});

describe("mixer.resetParameters", () => {
  test("example: Start the bells' synth over", () => withServer([{"method":"mixer.setParameter","params":{"strip":"bells","slot":0,"id":"tone","value":0.8}}], (s) => expectResult(s, "mixer.resetParameters", {"strip":"bells","slot":0}, {"parameters":[{"slot":0,"id":"tone","name":"Tone","min":0,"max":1,"default":0.25,"value":0.25},{"slot":0,"id":"release","name":"Release","min":0.01,"max":2,"default":0.12,"value":0.12,"unit":"s","mid":0.15}]}, ["/parameters/0/id","/parameters/0/value"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.setParameter","params":{"strip":"bells","slot":0,"id":"tone","value":0.8}}], (s) => expectEvent(s, "mixer.resetParameters", {"strip":"bells","slot":0}, "mixer.changed")));
  test("over OSC: Start the bells' synth over", () => withServer([{"method":"mixer.setParameter","params":{"strip":"bells","slot":0,"id":"tone","value":0.8}}], (s) => expectOscAccepted(s, "mixer.resetParameters", ["bells",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.resetParameters", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.resetParameters", { notAParam: 1 }, -32602)));
});

describe("mixer.varyParameters", () => {
  test("example: A variation of the bells' synth", () => withServer([], (s) => expectResult(s, "mixer.varyParameters", {"strip":"bells","slot":0,"amount":0.2,"seed":7}, {"changed":2,"parameters":[{"slot":0,"id":"tone","name":"Tone","min":0,"max":1,"default":0.25,"value":0.25},{"slot":0,"id":"release","name":"Release","min":0.01,"max":2,"default":0.12,"value":0.12,"unit":"s","mid":0.15}]}, ["/changed","/parameters/0/id","/parameters/1/id"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.varyParameters", {"strip":"bells","slot":0,"amount":0.2,"seed":7}, "mixer.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.varyParameters", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.varyParameters", { notAParam: 1 }, -32602)));
});

describe("mixer.presets", () => {
  test("example: A built-in synth has no presets", () => withServer([], (s) => expectResult(s, "mixer.presets", {"strip":"bells","slot":0}, {"presets":[],"canSave":false}, [])));
  test("example: No such slot", () => withServer([], (s) => expectError(s, "mixer.presets", {"strip":"bells","slot":99}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.presets", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.presets", { notAParam: 1 }, -32602)));
});

describe("mixer.applyPreset", () => {
  test("example: An unknown preset is not found", () => withServer([], (s) => expectError(s, "mixer.applyPreset", {"strip":"bells","slot":0,"name":"Glass"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.applyPreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.applyPreset", { notAParam: 1 }, -32602)));
});

describe("mixer.stepPreset", () => {
  test("example: A built-in synth has no presets to step through", () => withServer([], (s) => expectError(s, "mixer.stepPreset", {"strip":"bells","slot":0}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.stepPreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.stepPreset", { notAParam: 1 }, -32602)));
});

describe("mixer.savePreset", () => {
  test("example: A built-in synth takes no presets", () => withServer([], (s) => expectError(s, "mixer.savePreset", {"strip":"bells","slot":0,"name":"Glass"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.savePreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.savePreset", { notAParam: 1 }, -32602)));
});

describe("mixer.removePreset", () => {
  test("example: An unknown preset is not found", () => withServer([], (s) => expectError(s, "mixer.removePreset", {"strip":"bells","slot":0,"name":"Glass"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.removePreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.removePreset", { notAParam: 1 }, -32602)));
});

describe("export.start", () => {
  test("example: Export the mix and stems", () => withServer([], (s) => expectResult(s, "export.start", {"folder":"{tmp}/bounce","stems":true,"endSeconds":1}, {"running":true,"finished":false,"progress":0,"error":"","files":[],"seconds":1,"gainDb":0,"lufs":null,"peakDb":null}, ["/running"])));
  test("emits export.progress", () => withServer([], (s) => expectEvent(s, "export.start", {"folder":"{tmp}/bounce","stems":true,"endSeconds":1}, "export.progress")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "export.start", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "export.start", { notAParam: 1 }, -32602)));
});

describe("export.measure", () => {
  test("example: Measure the first second", () => withServer([], (s) => expectResult(s, "export.measure", {"endSeconds":1}, {"running":true,"finished":false,"progress":0,"error":"","files":[],"seconds":1,"gainDb":0,"lufs":null,"peakDb":null}, ["/running"])));
  test("emits export.progress", () => withServer([], (s) => expectEvent(s, "export.measure", {"endSeconds":1}, "export.progress")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "export.measure", { notAParam: 1 }, -32602)));
});

describe("export.get", () => {
  test("example: No export yet", () => withServer([], (s) => expectResult(s, "export.get", {}, {"running":false,"finished":false,"progress":0,"error":"","files":[],"seconds":0,"gainDb":0,"lufs":null,"peakDb":null}, ["/running"])));
  test("over OSC: No export yet", () => withServer([], (s) => expectOscAccepted(s, "export.get", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "export.get", { notAParam: 1 }, -32602)));
});

describe("export.cancel", () => {
  test("example: Cancel a long export", () => withServer([{"method":"export.start","params":{"folder":"{tmp}/long-bounce","endSeconds":600}}], (s) => expectResult(s, "export.cancel", {}, {"running":false,"finished":true,"progress":0,"error":"cancelled","files":[],"seconds":600,"gainDb":0,"lufs":null,"peakDb":null}, ["/running"])));
  test("emits export.progress", () => withServer([{"method":"export.start","params":{"folder":"{tmp}/long-bounce","endSeconds":600}}], (s) => expectEvent(s, "export.cancel", {}, "export.progress")));
  test("over OSC: Cancel a long export", () => withServer([{"method":"export.start","params":{"folder":"{tmp}/long-bounce","endSeconds":600}}], (s) => expectOscAccepted(s, "export.cancel", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "export.cancel", { notAParam: 1 }, -32602)));
});

describe("project.history", () => {
  test("example: One clip added", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "project.history", {}, {"undo":["Add clip"],"redo":[]}, ["/redo"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.history", { notAParam: 1 }, -32602)));
});

describe("project.undo", () => {
  test("example: Take back adding a clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "project.undo", {}, {"undo":[],"redo":["Add clip"],"done":1}, ["/redo","/done"])));
  test("emits project.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "project.undo", {}, "project.changed")));
  test("emits tracks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "project.undo", {}, "tracks.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "project.undo", {}, "clips.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.undo", { notAParam: 1 }, -32602)));
});

describe("project.redo", () => {
  test("example: Bring back an undone clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"project.undo","params":{}}], (s) => expectResult(s, "project.redo", {}, {"undo":["Add clip"],"redo":[],"done":1}, ["/redo","/done"])));
  test("emits project.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"project.undo","params":{}}], (s) => expectEvent(s, "project.redo", {}, "project.changed")));
  test("emits tracks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"project.undo","params":{}}], (s) => expectEvent(s, "project.redo", {}, "tracks.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"project.undo","params":{}}], (s) => expectEvent(s, "project.redo", {}, "clips.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.redo", { notAParam: 1 }, -32602)));
});

describe("project.insertTime", () => {
  test("example: Two seconds of room after the first second", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectResult(s, "project.insertTime", {"at":1,"length":2}, {"from":1,"length":2}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectEvent(s, "project.insertTime", {"at":1,"length":2}, "clips.changed")));
  test("example: A gap of no length", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectError(s, "project.insertTime", {"at":1,"length":1e-7}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.insertTime", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.insertTime", { notAParam: 1 }, -32602)));
});

describe("project.deleteTime", () => {
  test("example: Take out the second second", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectResult(s, "project.deleteTime", {"from":1,"to":2}, {"from":1,"length":1}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectEvent(s, "project.deleteTime", {"from":1,"to":2}, "clips.changed")));
  test("example: An end before the start", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectError(s, "project.deleteTime", {"from":2,"to":1}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.deleteTime", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.deleteTime", { notAParam: 1 }, -32602)));
});

describe("project.duplicateTime", () => {
  test("example: The first two seconds twice", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectResult(s, "project.duplicateTime", {"from":0,"to":2}, {"from":0,"length":2}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectEvent(s, "project.duplicateTime", {"from":0,"to":2}, "clips.changed")));
  test("example: An end before the start", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":8}}], (s) => expectError(s, "project.duplicateTime", {"from":2,"to":1}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.duplicateTime", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.duplicateTime", { notAParam: 1 }, -32602)));
});

describe("project.transpose", () => {
  test("example: Up a whole tone", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectResult(s, "project.transpose", {"semitones":2}, {"semitones":2,"clips":1}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectEvent(s, "project.transpose", {"semitones":2}, "clips.changed")));
  test("example: Nowhere is refused", () => withServer([], (s) => expectError(s, "project.transpose", {"semitones":0}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.transpose", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.transpose", { notAParam: 1 }, -32602)));
});

describe("project.humanize", () => {
  test("example: Every part a little looser", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":1,"pitch":60,"velocity":0.8},{"start":3,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectResult(s, "project.humanize", {}, {"clips":1,"notes":4}, ["/clips","/notes"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":1,"length":1,"pitch":60,"velocity":0.8},{"start":2,"length":1,"pitch":60,"velocity":0.8},{"start":3,"length":1,"pitch":60,"velocity":0.8}]}}], (s) => expectEvent(s, "project.humanize", {}, "clips.changed")));
  test("example: No change at all is refused", () => withServer([], (s) => expectError(s, "project.humanize", {"timing":0,"velocity":0}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.humanize", { notAParam: 1 }, -32602)));
});

describe("project.swing", () => {
  test("example: A light swing on every track", () => withServer([], (s) => expectResult(s, "project.swing", {"swing":0.25}, {"swing":0.25,"grid":0.5,"tracks":2}, [])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "project.swing", {"swing":0.25}, "track.changed")));
  test("example: An unknown track is refused", () => withServer([], (s) => expectError(s, "project.swing", {"swing":0.25,"grid":0.25,"tracks":["nope"]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.swing", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.swing", { notAParam: 1 }, -32602)));
});

describe("project.get", () => {
  test("example: Read the project", () => withServer([], (s) => expectResult(s, "project.get", {}, {"path":"","dirty":false,"sampleRate":48000}, ["/path"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.get", { notAParam: 1 }, -32602)));
});

describe("project.describe", () => {
  test("example: A short song with one clip", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am | F G"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "project.describe", {}, {"bars":4,"clips":1,"clocks":2,"seconds":8,"sections":2,"text":"Clock a: 120 BPM, 4/4, no key, 4 chords.\nClock b: 90 BPM, 7/8, no key.\nTracks:\n- drums (drums, midi, clock a): Click; 1 clip.\n- bells (bells, midi, clock b): Basic synth; 0 clips.\nSections on clock a:\nVerse: bars 1 to 2. C Am | F G. drums.\nChorus: bars 3 to 4. G | G. drums.\nThe song is 4 bars long (8 seconds).","tracks":2}, ["/text","/bars","/clips"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.describe", { notAParam: 1 }, -32602)));
});

describe("project.review", () => {
  test("example: Notes on a clock without key or chords", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":4,"pitch":60}]}}], (s) => expectResult(s, "project.review", {}, {"findings":[{"kind":"emptyTracks","method":"tracks.removeEmpty","text":"bells has no clips.","tracks":["bells"]},{"clock":"a","kind":"noKey","method":"clocks.keyFromParts","text":"Clock a has no key, so the tools that follow the key have nothing to go by."},{"clock":"a","kind":"noChords","method":"clocks.chordsFromParts","text":"Clock a has no chords written, though its parts play notes."}],"text":"- bells has no clips.\n- Clock a has no key, so the tools that follow the key have nothing to go by.\n- Clock a has no chords written, though its parts play notes."}, ["/text"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.review", { notAParam: 1 }, -32602)));
});

describe("project.finish", () => {
  test("example: A song sketched from a chart gets fills, an ending, levels and a first mix", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}},{"method":"clocks.writeChart","params":{"clock":"A","text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}},{"method":"clips.partsFromChords","params":{"clock":"A"}},{"method":"markers.arrangeByName","params":{}}], (s) => expectResult(s, "project.finish", {}, {"findings":[{"kind":"emptyTracks","method":"tracks.removeEmpty","text":"Vocal has no clips.","tracks":["t6"]},{"clock":"A","kind":"noTune","method":"clips.fromChords","text":"No part on clock A carries a tune: the parts above the bass play chords or long notes."},{"kind":"noBridge","marker":"m5","method":"markers.addBridge","text":"The song has 2 verses and 2 choruses and no bridge, break or solo between them."}],"listening":false,"steps":[{"count":7,"method":"markers.varyByName","step":"setApart"},{"count":4,"method":"markers.fillBefore","step":"fills"},{"count":4,"method":"markers.crash","step":"crashes"},{"count":5,"method":"clips.addEnding","step":"ending"},{"count":337,"method":"markers.dynamicsByName","step":"dynamics"},{"count":2,"method":"tracks.spreadPans","step":"pans"},{"count":4,"method":"tracks.roughLevels","step":"levels"}],"text":"- Vocal has no clips.\n- No part on clock A carries a tune: the parts above the bass play chords or long notes.\n- The song has 2 verses and 2 choruses and no bridge, break or solo between them."}, ["/steps/0/step","/text"])));
  test("emits clips.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}},{"method":"clocks.writeChart","params":{"clock":"A","text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}},{"method":"clips.partsFromChords","params":{"clock":"A"}},{"method":"markers.arrangeByName","params":{}}], (s) => expectEvent(s, "project.finish", {}, "clips.changed")));
  test("emits track.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}},{"method":"clocks.writeChart","params":{"clock":"A","text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}},{"method":"clips.partsFromChords","params":{"clock":"A"}},{"method":"markers.arrangeByName","params":{}}], (s) => expectEvent(s, "project.finish", {}, "track.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.finish", { notAParam: 1 }, -32602)));
});

describe("project.fromChart", () => {
  test("example: The band template plays a song of six sections", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectResult(s, "project.fromChart", {"text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}, {"added":[],"clock":"A","effects":[],"end":80,"findings":[{"kind":"emptyTracks","method":"tracks.removeEmpty","text":"Vocal has no clips.","tracks":["t6"]},{"clock":"A","kind":"noTune","method":"clips.fromChords","text":"No part on clock A carries a tune: the parts above the bass play chords or long notes."},{"kind":"noBridge","marker":"m5","method":"markers.addBridge","text":"The song has 2 verses and 2 choruses and no bridge, break or solo between them."}],"listening":false,"markers":[{"colour":0,"end":null,"id":"m1","name":"Intro","seconds":0},{"colour":1,"end":null,"id":"m2","name":"Verse","seconds":4.363636363636363},{"colour":2,"end":null,"id":"m3","name":"Chorus","seconds":13.090909090909092},{"colour":1,"end":null,"id":"m4","name":"Verse","seconds":21.818181818181817},{"colour":2,"end":null,"id":"m5","name":"Chorus","seconds":30.545454545454547},{"colour":3,"end":null,"id":"m6","name":"Outro","seconds":39.27272727272727}],"parts":[{"part":"chords","track":"t4"},{"part":"strum","track":"t3"},{"part":"line","track":"t5"},{"part":"bassFifths","track":"t2"},{"part":"beat","track":"t1"}],"steps":[{"count":7,"method":"markers.varyByName","step":"setApart"},{"count":4,"method":"markers.fillBefore","step":"fills"},{"count":4,"method":"markers.crash","step":"crashes"},{"count":5,"method":"clips.addEnding","step":"ending"},{"count":337,"method":"markers.dynamicsByName","step":"dynamics"},{"count":2,"method":"tracks.spreadPans","step":"pans"},{"count":4,"method":"tracks.roughLevels","step":"levels"}],"style":"rock","text":"- Vocal has no clips.\n- No part on clock A carries a tune: the parts above the bass play chords or long notes.\n- The song has 2 verses and 2 choruses and no bridge, break or solo between them."}, ["/clock","/markers/0/name","/parts/0/part","/steps/0/step"])));
  test("emits clips.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectEvent(s, "project.fromChart", {"text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}, "clips.changed")));
  test("emits track.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectEvent(s, "project.fromChart", {"text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}, "track.changed")));
  test("emits markers.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectEvent(s, "project.fromChart", {"text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}, "markers.changed")));
  test("emits clocks.changed", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectEvent(s, "project.fromChart", {"text":"Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"}, "clocks.changed")));
  test("example: A chart with no chords is refused", () => withServer([{"method":"project.new","params":{"template":"band"}},{"method":"clocks.setKey","params":{"clock":"A","root":7,"scale":"major"}}], (s) => expectError(s, "project.fromChart", {"text":"Verse:"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.fromChart", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.fromChart", { notAParam: 1 }, -32602)));
});

describe("project.stockChart", () => {
  test("example: A bossa nova in D", () => withServer([], (s) => expectResult(s, "project.stockChart", {"style":"bossa","root":2}, {"style":"bossa","text":"D Major, 132 BPM, 4/4\nIntro:\nDmaj7 | Bm7 | Em7 | A7\nVerse:\nDmaj7 | Bm7 | Em7 | A7\nDmaj7 | Bm7 | Em7 | A7\nChorus:\nGmaj7 | F#m7 | Em7 | A7\nGmaj7 | F#m7 | Em7 | A7\nVerse:\nDmaj7 | Bm7 | Em7 | A7\nDmaj7 | Bm7 | Em7 | A7\nChorus:\nGmaj7 | F#m7 | Em7 | A7\nGmaj7 | F#m7 | Em7 | A7\nOutro:\nDmaj7 | Dmaj7\n","variation":0,"variations":3}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.stockChart", { notAParam: 1 }, -32602)));
});

describe("project.styles", () => {
  test("example: The styles", () => withServer([], (s) => expectResult(s, "project.styles", {}, {"styles":[{"bass":"bassFifths","beat":"Backbeat","beats":4,"bpm":120,"charts":3,"chords":"chords","id":"rock","meter":"4/4","minor":false,"swung":false},{"bass":"bass","beat":"Half-time","beats":4,"bpm":72,"charts":3,"chords":"chords","id":"ballad","meter":"4/4","minor":false,"swung":false},{"bass":"bassOctaves","beat":"Disco","beats":4,"bpm":118,"charts":3,"chords":"offbeat","id":"disco","meter":"4/4","minor":true,"swung":false},{"bass":"bass","beat":"One drop","beats":4,"bpm":76,"charts":3,"chords":"offbeat","id":"reggae","meter":"4/4","minor":false,"swung":false},{"bass":"bassFifths","beat":"Bossa nova","beats":4,"bpm":132,"charts":3,"chords":"stabs","id":"bossa","meter":"4/4","minor":false,"swung":false},{"bass":"bassWalk","beat":"Ride swing","beats":4,"bpm":140,"charts":3,"chords":"stabs","id":"swing","meter":"4/4","minor":false,"swung":true},{"bass":"bassOctaves","beat":"Four on the floor","beats":4,"bpm":124,"charts":3,"chords":"offbeat","id":"house","meter":"4/4","minor":true,"swung":false},{"bass":"bass","beat":"Boom bap","beats":4,"bpm":90,"charts":3,"chords":"chords","id":"hiphop","meter":"4/4","minor":true,"swung":false},{"bass":"bassWalk","beat":"Shuffle","beats":4,"bpm":100,"charts":3,"chords":"stabs","id":"shuffle","meter":"4/4","minor":false,"swung":true},{"bass":"bassFifths","beat":"Motown","beats":4,"bpm":112,"charts":3,"chords":"stabs","id":"motown","meter":"4/4","minor":false,"swung":false},{"bass":"bassOctaves","beat":"Funk","beats":4,"bpm":104,"charts":3,"chords":"stabs","id":"funk","meter":"4/4","minor":true,"swung":false},{"bass":"bass","beat":"Dembow","beats":4,"bpm":92,"charts":3,"chords":"offbeat","id":"reggaeton","meter":"4/4","minor":true,"swung":false},{"bass":"bass","beat":"Trap","beats":4,"bpm":140,"charts":3,"chords":"chords","id":"trap","meter":"4/4","minor":true,"swung":false},{"bass":"bass","beat":"Waltz","beats":3,"bpm":96,"charts":3,"chords":"afterbeats","id":"waltz","meter":"3/4","minor":false,"swung":false},{"bass":"bass","beat":"Six eight","beats":6,"bpm":84,"charts":3,"chords":"arpeggio","id":"sixeight","meter":"6/8","minor":false,"swung":false},{"bass":"bass","beat":"Slow blues","beats":12,"bpm":90,"charts":3,"chords":"arpeggio","id":"twelveeight","meter":"12/8","minor":false,"swung":false},{"bass":"bass","beat":"Five four","beats":5,"bpm":152,"charts":3,"chords":"stabs","id":"fivefour","meter":"5/4","minor":true,"swung":false},{"bass":"bass","beat":"Seven eight","beats":7,"bpm":126,"charts":3,"chords":"arpeggio","id":"seveneight","meter":"7/8","minor":false,"swung":false}]}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.styles", { notAParam: 1 }, -32602)));
});

describe("project.restyle", () => {
  test("example: The same song as a disco track", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C F | G C"}},{"method":"clips.partsFromChords","params":{"clock":"a"}}], (s) => expectResult(s, "project.restyle", {"style":"disco"}, {"clips":[{"clip":"c1","part":"beat","track":"drums"}],"clock":"a","style":"disco","was":"rock"}, ["/clock","/style","/was","/clips/0/part","/clips/0/track"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C F | G C"}},{"method":"clips.partsFromChords","params":{"clock":"a"}}], (s) => expectEvent(s, "project.restyle", {"style":"disco"}, "clips.changed")));
  test("example: A song with nothing a style decides", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C F | G C"}}], (s) => expectError(s, "project.restyle", {"style":"swing"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.restyle", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.restyle", { notAParam: 1 }, -32602)));
});

describe("project.new", () => {
  test("example: New project", () => withServer([], (s) => expectResult(s, "project.new", {}, {"path":"","dirty":false,"sampleRate":48000}, ["/path","/dirty"])));
  test("emits project.changed", () => withServer([], (s) => expectEvent(s, "project.new", {}, "project.changed")));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "project.new", {}, "tracks.changed")));
  test("example: From the song starter", () => withServer([], (s) => expectResult(s, "project.new", {"template":"song-starter"}, {"path":"","dirty":false,"sampleRate":48000}, ["/path","/dirty"])));
  test("emits project.changed", () => withServer([], (s) => expectEvent(s, "project.new", {"template":"song-starter"}, "project.changed")));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "project.new", {"template":"song-starter"}, "tracks.changed")));
  test("example: An unknown template is not found", () => withServer([], (s) => expectError(s, "project.new", {"template":"nope"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.new", { notAParam: 1 }, -32602)));
});

describe("project.templates", () => {
  test("example: The built-in templates", () => withServer([], (s) => expectResult(s, "project.templates", {}, {"templates":[{"id":"ambient","name":"Ambient","description":"Glass, air, a felt piano, chimes, weather and a drone, all feeding a long shimmer, at 72 BPM.","builtin":true},{"id":"band","name":"Band","description":"Drums, bass guitar, electric guitar, piano and organ, a vocal track and a shared room, at 110 BPM.","builtin":true},{"id":"demo","name":"Demo song","description":"A short finished lo-fi tune to play, pull apart and change: sixteen bars at 80 BPM.","builtin":true},{"id":"electronic","name":"Electronic","description":"Drums, an 808 bass, a pluck with echoes, a pad, a lead and a riser, with a limiter on the way out, at 126 BPM.","builtin":true},{"id":"lo-fi","name":"Lo-fi","description":"Dusty drums, upright bass, electric piano on tape, kalimba and nylon guitar, with vinyl on the way out, at 80 BPM.","builtin":true},{"id":"orchestra","name":"Orchestra sketch","description":"Strings, a solo cello, pizzicato, flute, clarinet, horns, harp and timpani in one hall, at 96 BPM.","builtin":true},{"id":"recording-session","name":"Recording session","description":"Four audio tracks, the metronome on and a one-bar count-in.","builtin":true},{"id":"song-starter","name":"Song starter","description":"Drums, bass, keys and two audio tracks at 120 BPM.","builtin":true}]}, ["/templates/0/id","/templates/1/name"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.templates", { notAParam: 1 }, -32602)));
});

describe("project.saveTemplate", () => {
  test("example: Keep this setup", () => withServer([], (s) => expectResult(s, "project.saveTemplate", {"name":"My band"}, {"id":"My band","name":"My band","builtin":false}, ["/id","/builtin"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.saveTemplate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.saveTemplate", { notAParam: 1 }, -32602)));
});

describe("project.save", () => {
  test("example: Save to a folder", () => withServer([], (s) => expectResult(s, "project.save", {"folder":"{tmp}/my-song"}, {"path":"{tmp}/my-song","dirty":false,"sampleRate":48000}, ["/path","/dirty"])));
  test("emits project.changed", () => withServer([], (s) => expectEvent(s, "project.save", {"folder":"{tmp}/my-song"}, "project.changed")));
  test("example: A folder that cannot be written is refused", () => withServer([], (s) => expectError(s, "project.save", {"folder":"/proc/signalbox-cannot-write-here"}, 1006)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.save", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.save", { notAParam: 1 }, -32602)));
});

describe("project.open", () => {
  test("example: Open a saved project", () => withServer([{"method":"project.save","params":{"folder":"{tmp}/my-song"}}], (s) => expectResult(s, "project.open", {"path":"{tmp}/my-song"}, {"path":"{tmp}/my-song","dirty":false,"sampleRate":48000}, ["/dirty"])));
  test("emits project.changed", () => withServer([{"method":"project.save","params":{"folder":"{tmp}/my-song"}}], (s) => expectEvent(s, "project.open", {"path":"{tmp}/my-song"}, "project.changed")));
  test("emits tracks.changed", () => withServer([{"method":"project.save","params":{"folder":"{tmp}/my-song"}}], (s) => expectEvent(s, "project.open", {"path":"{tmp}/my-song"}, "tracks.changed")));
  test("example: A missing project is refused", () => withServer([], (s) => expectError(s, "project.open", {"path":"/no/such/project"}, 1006)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.open", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.open", { notAParam: 1 }, -32602)));
});

describe("theme.list", () => {
  test("example: The built-in themes", () => withServer([], (s) => expectResult(s, "theme.list", {}, {"active":"dark","themes":[{"id":"dark","name":"Dark","source":"built-in","active":true,"dark":true},{"id":"flare","name":"Flare","source":"built-in","active":false,"dark":true},{"id":"light","name":"Light","source":"built-in","active":false,"dark":false}]}, ["/active","/themes/0/id","/themes/2/dark"])));
  test("over OSC: The built-in themes", () => withServer([], (s) => expectOscAccepted(s, "theme.list", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.list", { notAParam: 1 }, -32602)));
});

describe("theme.get", () => {
  test("example: The light theme's accent colour", () => withServer([], (s) => expectResult(s, "theme.get", {"id":"light"}, {"id":"light","name":"Light","source":"built-in","dark":false,"description":"Light panels for bright rooms.","colors":{"accent":"#1f7ae0ff"},"fonts":{"family":""},"metrics":{"radius":4}}, ["/id","/colors/accent","/dark"])));
  test("over OSC: The light theme's accent colour", () => withServer([], (s) => expectOscAccepted(s, "theme.get", ["light"])));
  test("example: An unknown theme is not found", () => withServer([], (s) => expectError(s, "theme.get", {"id":"nope"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.get", { notAParam: 1 }, -32602)));
});

describe("theme.set", () => {
  test("example: Switch to the light theme", () => withServer([], (s) => expectResult(s, "theme.set", {"id":"light"}, {"id":"light","name":"Light","source":"built-in","dark":false,"colors":{},"fonts":{},"metrics":{}}, ["/id"])));
  test("emits theme.changed", () => withServer([], (s) => expectEvent(s, "theme.set", {"id":"light"}, "theme.changed")));
  test("over OSC: Switch to the light theme", () => withServer([], (s) => expectOscAccepted(s, "theme.set", ["light"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "theme.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.set", { notAParam: 1 }, -32602)));
});

describe("theme.save", () => {
  test("example: A dark theme with an orange accent", () => withServer([], (s) => expectResult(s, "theme.save", {"theme":{"id":"ember","name":"Ember","colors":{"accent":"#ff7a1a","controlFill":"#ff7a1a"}},"activate":true}, {"id":"ember","name":"Ember","source":"user","dark":true,"colors":{"accent":"#ff7a1aff","panel":"#1f2125ff"},"fonts":{},"metrics":{}}, ["/id","/source","/colors/accent","/colors/panel"])));
  test("emits theme.changed", () => withServer([], (s) => expectEvent(s, "theme.save", {"theme":{"id":"ember","name":"Ember","colors":{"accent":"#ff7a1a","controlFill":"#ff7a1a"}},"activate":true}, "theme.changed")));
  test("example: Unknown tokens are refused", () => withServer([], (s) => expectError(s, "theme.save", {"theme":{"id":"oops","colors":{"acent":"#ff0000"}}}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "theme.save", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.save", { notAParam: 1 }, -32602)));
});

describe("theme.remove", () => {
  test("example: Remove a saved theme", () => withServer([{"method":"theme.save","params":{"theme":{"id":"ember"}}}], (s) => expectResult(s, "theme.remove", {"id":"ember"}, {"removed":true}, ["/removed"])));
  test("emits theme.changed", () => withServer([{"method":"theme.save","params":{"theme":{"id":"ember"}}}], (s) => expectEvent(s, "theme.remove", {"id":"ember"}, "theme.changed")));
  test("over OSC: Remove a saved theme", () => withServer([{"method":"theme.save","params":{"theme":{"id":"ember"}}}], (s) => expectOscAccepted(s, "theme.remove", ["ember"])));
  test("example: Built-in themes stay", () => withServer([], (s) => expectError(s, "theme.remove", {"id":"dark"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "theme.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.remove", { notAParam: 1 }, -32602)));
});

describe("theme.tokens", () => {
  test("example: The first token", () => withServer([], (s) => expectResult(s, "theme.tokens", {}, {"tokens":[{"group":"colors","name":"window","default":"#16171a","description":"Window background behind everything"}]}, ["/tokens/0/name"])));
  test("over OSC: The first token", () => withServer([], (s) => expectOscAccepted(s, "theme.tokens", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.tokens", { notAParam: 1 }, -32602)));
});

describe("theme.check", () => {
  test("example: A misspelt token", () => withServer([], (s) => expectResult(s, "theme.check", {"theme":{"id":"oops","colors":{"acent":"#ff0000"}}}, {"ok":false,"problems":["Unknown token colors.acent (see theme.tokens)"]}, ["/ok","/problems/0"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "theme.check", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "theme.check", { notAParam: 1 }, -32602)));
});

describe("layout.list", () => {
  test("example: The built-in layouts", () => withServer([], (s) => expectResult(s, "layout.list", {}, {"active":"default","modified":false,"layouts":[{"id":"compact","name":"Compact tracks","description":"","source":"built-in"}]}, ["/active","/modified","/layouts/0/id"])));
  test("over OSC: The built-in layouts", () => withServer([], (s) => expectOscAccepted(s, "layout.list", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.list", { notAParam: 1 }, -32602)));
});

describe("layout.get", () => {
  test("example: Where the mixer starts", () => withServer([], (s) => expectResult(s, "layout.get", {"id":"default"}, {"id":"default","regions":{"bottom":{"views":["mix","devices","editor"]}},"floating":[],"tracks":{"header":"left"}}, ["/id","/regions/bottom/views/0","/tracks/header"])));
  test("over OSC: Where the mixer starts", () => withServer([], (s) => expectOscAccepted(s, "layout.get", ["default"])));
  test("example: An unknown layout is not found", () => withServer([], (s) => expectError(s, "layout.get", {"id":"nope"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.get", { notAParam: 1 }, -32602)));
});

describe("layout.set", () => {
  test("example: Switch to tracks with their headers on the right", () => withServer([], (s) => expectResult(s, "layout.set", {"id":"headers-right"}, {"id":"headers-right","regions":{},"floating":[],"tracks":{"header":"right"}}, ["/id","/tracks/header"])));
  test("emits layout.changed", () => withServer([], (s) => expectEvent(s, "layout.set", {"id":"headers-right"}, "layout.changed")));
  test("over OSC: Switch to tracks with their headers on the right", () => withServer([], (s) => expectOscAccepted(s, "layout.set", ["headers-right"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "layout.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.set", { notAParam: 1 }, -32602)));
});

describe("layout.save", () => {
  test("example: The mixer in the right rail", () => withServer([], (s) => expectResult(s, "layout.save", {"layout":{"id":"mix-right","name":"Mix on the right","regions":{"right":{"open":true,"size":520,"views":["mix"],"active":"mix"}}},"activate":true}, {"id":"mix-right","regions":{"right":{"views":["mix"]},"bottom":{"open":false}},"floating":[],"tracks":{"height":72}}, ["/id","/regions/right/views/0","/regions/bottom/open","/tracks/height"])));
  test("emits layout.changed", () => withServer([], (s) => expectEvent(s, "layout.save", {"layout":{"id":"mix-right","name":"Mix on the right","regions":{"right":{"open":true,"size":520,"views":["mix"],"active":"mix"}}},"activate":true}, "layout.changed")));
  test("example: Unknown regions are refused", () => withServer([], (s) => expectError(s, "layout.save", {"layout":{"id":"oops","regions":{"top":{}}}}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "layout.save", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.save", { notAParam: 1 }, -32602)));
});

describe("layout.remove", () => {
  test("example: Remove a saved layout", () => withServer([{"method":"layout.save","params":{"layout":{"id":"mine"}}}], (s) => expectResult(s, "layout.remove", {"id":"mine"}, {"removed":true}, ["/removed"])));
  test("emits layout.changed", () => withServer([{"method":"layout.save","params":{"layout":{"id":"mine"}}}], (s) => expectEvent(s, "layout.remove", {"id":"mine"}, "layout.changed")));
  test("over OSC: Remove a saved layout", () => withServer([{"method":"layout.save","params":{"layout":{"id":"mine"}}}], (s) => expectOscAccepted(s, "layout.remove", ["mine"])));
  test("example: Built-in layouts stay", () => withServer([], (s) => expectError(s, "layout.remove", {"id":"default"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "layout.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.remove", { notAParam: 1 }, -32602)));
});

describe("layout.check", () => {
  test("example: A header on the wrong side", () => withServer([], (s) => expectResult(s, "layout.check", {"layout":{"id":"oops","tracks":{"header":"top"}}}, {"ok":false,"problems":["tracks.header must be \"left\" or \"right\""]}, ["/ok","/problems/0"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "layout.check", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "layout.check", { notAParam: 1 }, -32602)));
});

describe("extensions.list", () => {
  test("example: List extensions", () => withServer([], (s) => expectResult(s, "extensions.list", {}, {"extensions":[]}, ["/extensions"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.list", { notAParam: 1 }, -32602)));
});

describe("extensions.install", () => {
  test("example: Install the step sequencer", () => withServer([], (s) => expectResult(s, "extensions.install", {"path":"{repo}/extensions/step-sequencer"}, {"id":"org.signalbox.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":true,"state":"running","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.signalbox.step-sequencer/","views":[{"id":"org.signalbox.step-sequencer/pattern","title":"Step sequencer","region":"bottom","url":"/extensions/org.signalbox.step-sequencer/index.html"}],"error":""}, ["/id","/enabled","/permissions"])));
  test("emits extensions.changed", () => withServer([], (s) => expectEvent(s, "extensions.install", {"path":"{repo}/extensions/step-sequencer"}, "extensions.changed")));
  test("example: A folder without a manifest is refused", () => withServer([], (s) => expectError(s, "extensions.install", {"path":"/no/such/extension"}, 1008)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.install", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.install", { notAParam: 1 }, -32602)));
});

describe("extensions.uninstall", () => {
  test("example: Uninstall the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.uninstall", {"extension":"org.signalbox.step-sequencer"}, {"removed":"org.signalbox.step-sequencer"}, ["/removed"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.uninstall", {"extension":"org.signalbox.step-sequencer"}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.uninstall", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.uninstall", { notAParam: 1 }, -32602)));
});

describe("extensions.setEnabled", () => {
  test("example: Disable the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.setEnabled", {"extension":"org.signalbox.step-sequencer","enabled":false}, {"id":"org.signalbox.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":false,"state":"stopped","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.signalbox.step-sequencer/","views":[{"id":"org.signalbox.step-sequencer/pattern","title":"Step sequencer","region":"bottom","url":"/extensions/org.signalbox.step-sequencer/index.html"}],"error":""}, ["/enabled","/state"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.setEnabled", {"extension":"org.signalbox.step-sequencer","enabled":false}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.setEnabled", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.setEnabled", { notAParam: 1 }, -32602)));
});

describe("extensions.restart", () => {
  test("example: Restart the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.restart", {"extension":"org.signalbox.step-sequencer"}, {"id":"org.signalbox.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":true,"state":"running","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.signalbox.step-sequencer/","views":[{"id":"org.signalbox.step-sequencer/pattern","title":"Step sequencer","region":"bottom","url":"/extensions/org.signalbox.step-sequencer/index.html"}],"error":""}, ["/id","/enabled"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.restart", {"extension":"org.signalbox.step-sequencer"}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.restart", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.restart", { notAParam: 1 }, -32602)));
});

describe("extensions.grant", () => {
  test("example: Nothing waiting: the extension is returned as it is", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.grant", {"extension":"org.signalbox.step-sequencer"}, {"id":"org.signalbox.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":true,"state":"running","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.signalbox.step-sequencer/","views":[{"id":"org.signalbox.step-sequencer/pattern","title":"Step sequencer","region":"bottom","url":"/extensions/org.signalbox.step-sequencer/index.html"}],"error":"","pendingPermissions":[]}, ["/id","/pendingPermissions"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.grant", {"extension":"org.signalbox.step-sequencer"}, "extensions.changed")));
  test("example: A permission it does not ask for", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectError(s, "extensions.grant", {"extension":"org.signalbox.step-sequencer","permissions":["mixer"]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.grant", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.grant", { notAParam: 1 }, -32602)));
});

describe("extensions.logs", () => {
  test("example: Why did the step sequencer stop?", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.logs", {"extension":"org.signalbox.step-sequencer","lines":20}, {"extension":"org.signalbox.step-sequencer","lines":[{"stream":"host","line":"started","atMs":1765310400000}]}, ["/extension"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.logs", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.logs", { notAParam: 1 }, -32602)));
});

describe("events.subscribe", () => {
  test("example: Follow the clocks", () => withServer([], (s) => expectResult(s, "events.subscribe", {"events":["clocks.tick","transport.changed"]}, {"events":["clocks.tick","transport.changed"]}, ["/events"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "events.subscribe", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "events.subscribe", { notAParam: 1 }, -32602)));
});

describe("events.unsubscribe", () => {
  test("example: Drop clock ticks", () => withServer([], (s) => expectResult(s, "events.unsubscribe", {"events":["clocks.tick"]}, {"events":[]}, ["/events"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "events.unsubscribe", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "events.unsubscribe", { notAParam: 1 }, -32602)));
});

describe("sync.get", () => {
  test("example: Read the sync settings", () => withServer([], (s) => expectResult(s, "sync.get", {}, {"midiClockOut":"","midiClockIn":"","link":"","linkAvailable":false,"linkPeers":0,"midiClockInBpm":0,"timecodeFps":0,"timecodeOffsetSeconds":0,"timecodeIn":false,"ltcInput":0,"timecodeInHeard":null,"timecodeInFps":0}, ["/midiClockOut","/link"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "sync.get", { notAParam: 1 }, -32602)));
});

describe("sync.set", () => {
  test("example: Send clock A as MIDI clock", () => withServer([], (s) => expectResult(s, "sync.set", {"midiClockOut":"a"}, {"midiClockOut":"a","midiClockIn":"","link":"","linkAvailable":false,"linkPeers":0,"midiClockInBpm":0,"timecodeFps":0,"timecodeOffsetSeconds":0,"timecodeIn":false,"ltcInput":0,"timecodeInHeard":null,"timecodeInFps":0}, ["/midiClockOut"])));
  test("example: Send timecode at 25 frames a second, with the timeline starting at one hour", () => withServer([], (s) => expectResult(s, "sync.set", {"timecodeFps":25,"timecodeOffsetSeconds":3600}, {"midiClockOut":"","midiClockIn":"","link":"","linkAvailable":false,"linkPeers":0,"midiClockInBpm":0,"timecodeFps":25,"timecodeOffsetSeconds":3600,"timecodeIn":false,"ltcInput":0,"timecodeInHeard":null,"timecodeInFps":0}, ["/timecodeFps","/timecodeOffsetSeconds"])));
  test("example: Follow incoming MIDI timecode", () => withServer([], (s) => expectResult(s, "sync.set", {"timecodeIn":true}, {"midiClockOut":"","midiClockIn":"","link":"","linkAvailable":false,"linkPeers":0,"midiClockInBpm":0,"timecodeFps":0,"timecodeOffsetSeconds":0,"timecodeIn":true,"ltcInput":0,"timecodeInHeard":null,"timecodeInFps":0}, [])));
  test("example: Follow timecode as audio (LTC) on the second input", () => withServer([], (s) => expectResult(s, "sync.set", {"ltcInput":2}, {"midiClockOut":"","midiClockIn":"","link":"","linkAvailable":false,"linkPeers":0,"midiClockInBpm":0,"timecodeFps":0,"timecodeOffsetSeconds":0,"timecodeIn":false,"ltcInput":2,"timecodeInHeard":null,"timecodeInFps":0}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "sync.set", { notAParam: 1 }, -32602)));
});

describe("clips.trim", () => {
  test("example: Keep the middle of a MIDI clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.trim", {"track":"bells","clip":"c1","start":1,"end":3}, {"id":"c1","type":"midi","name":"","start":1,"length":2,"notes":[],"offset":1}, ["/start","/length","/offset"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.trim", {"track":"bells","clip":"c1","start":1,"end":3}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.trim", {"track":"bells","clip":"nope","start":0,"end":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.trim", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.trim", { notAParam: 1 }, -32602)));
});

describe("clips.split", () => {
  test("example: Cut a four-quarter clip in the middle", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.split", {"track":"bells","clip":"c1","at":2}, {"clips":[{"id":"c1","type":"midi","name":"","start":0,"length":2,"notes":[]},{"id":"c2","type":"midi","name":"","start":2,"length":2,"notes":[],"offset":2}]}, ["/clips/0/length","/clips/1/start","/clips/1/offset"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.split", {"track":"bells","clip":"c1","at":2}, "clips.changed")));
  test("example: A cut outside the clip is refused", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.split", {"track":"bells","clip":"c1","at":9}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.split", {"track":"bells","clip":"nope","at":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.split", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.split", { notAParam: 1 }, -32602)));
});

describe("clips.arrange", () => {
  test("example: Swap two clips", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":4,"length":2}}], (s) => expectResult(s, "clips.arrange", {"track":"bells","clips":["c2","c1"]}, {"clips":[{"id":"c2","type":"midi","name":"","start":0,"length":2,"notes":[]},{"id":"c1","type":"midi","name":"","start":2,"length":4,"notes":[]}]}, ["/clips/0/id","/clips/0/start","/clips/1/start"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":4,"length":2}}], (s) => expectEvent(s, "clips.arrange", {"track":"bells","clips":["c2","c1"]}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.arrange", {"track":"bells","clips":["nope","c1"]}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.arrange", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.arrange", { notAParam: 1 }, -32602)));
});

describe("clips.splitAt", () => {
  test("example: Cut a track's clips at one second", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.splitAt", {"at":[1],"tracks":["bells"]}, {"pieces":[{"track":"bells","clip":"c2"}]}, ["/pieces/0/track"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.splitAt", {"at":[1],"tracks":["bells"]}, "clips.changed")));
  test("example: Naming neither clips nor tracks is refused", () => withServer([], (s) => expectError(s, "clips.splitAt", {"at":[1]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.splitAt", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.splitAt", { notAParam: 1 }, -32602)));
});

describe("clips.crop", () => {
  test("example: Keep the second beat of a one-bar clip", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.crop", {"from":0.5,"to":1,"tracks":["drums"]}, {"clips":[{"id":"c1","type":"midi","name":"","muted":false,"lane":0,"start":1,"length":1,"notes":[],"offset":1}]}, ["/clips/0/start","/clips/0/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.crop", {"from":0.5,"to":1,"tracks":["drums"]}, "clips.changed")));
  test("example: Naming neither clips nor tracks is refused", () => withServer([], (s) => expectError(s, "clips.crop", {"from":0,"to":1}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.crop", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.crop", { notAParam: 1 }, -32602)));
});

describe("clips.clear", () => {
  test("example: Take the second beat out of a one-bar clip", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.clear", {"from":0.5,"to":1,"tracks":["drums"]}, {"removed":1}, ["/removed"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.clear", {"from":0.5,"to":1,"tracks":["drums"]}, "clips.changed")));
  test("example: An end before the start is refused", () => withServer([], (s) => expectError(s, "clips.clear", {"from":2,"to":1}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.clear", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.clear", { notAParam: 1 }, -32602)));
});

describe("clips.link", () => {
  test("example: Make the second clip a linked copy of the first", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"pitch":60,"length":1,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":4,"length":4}}], (s) => expectResult(s, "clips.link", {"clips":[{"track":"bells","clip":"c1"},{"track":"bells","clip":"c2"}]}, {"link":"k1","clips":[{"track":"bells","clip":"c1"},{"track":"bells","clip":"c2"}]}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"pitch":60,"length":1,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":4,"length":4}}], (s) => expectEvent(s, "clips.link", {"clips":[{"track":"bells","clip":"c1"},{"track":"bells","clip":"c2"}]}, "clips.changed")));
  test("example: One clip is not enough", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"pitch":60,"length":1,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"bells","start":4,"length":4}}], (s) => expectError(s, "clips.link", {"clips":[{"track":"bells","clip":"c1"},{"track":"bells","clip":"c1"}]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.link", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.link", { notAParam: 1 }, -32602)));
});

describe("clips.unlink", () => {
  test("example: A clip that is not linked is left alone", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4,"notes":[{"start":0,"pitch":60,"length":1,"velocity":0.8}]}}], (s) => expectResult(s, "clips.unlink", {"clips":[{"track":"bells","clip":"c1"}]}, {"unlinked":0}, [])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.unlink", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.unlink", { notAParam: 1 }, -32602)));
});

describe("clips.capture", () => {
  test("example: Keep the note just played", () => withServer([{"method":"tracks.playNote","params":{"track":"bells","note":60,"velocity":0.9}},{"method":"tracks.playNote","params":{"track":"bells","note":60,"velocity":0}}], (s) => expectResult(s, "clips.capture", {"track":"bells"}, {"clips":[{"track":"bells","clip":"c1"}]}, [])));
  test("emits clips.changed", () => withServer([{"method":"tracks.playNote","params":{"track":"bells","note":60,"velocity":0.9}},{"method":"tracks.playNote","params":{"track":"bells","note":60,"velocity":0}}], (s) => expectEvent(s, "clips.capture", {"track":"bells"}, "clips.changed")));
  test("example: Nothing was played", () => withServer([], (s) => expectError(s, "clips.capture", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.capture", { notAParam: 1 }, -32602)));
});

describe("clips.join", () => {
  test("example: Join two MIDI clips with a gap between them", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":6,"length":2}}], (s) => expectResult(s, "clips.join", {"track":"bells","clips":["c1","c2"]}, {"id":"c3","type":"midi","name":"","start":0,"length":8,"notes":[]}, ["/start","/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":6,"length":2}}], (s) => expectEvent(s, "clips.join", {"track":"bells","clips":["c1","c2"]}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.join", {"track":"bells","clips":["c1","nope"]}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.join", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.join", { notAParam: 1 }, -32602)));
});

describe("clips.duplicate", () => {
  test("example: Copy a clip to quarter 8", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.duplicate", {"track":"bells","clip":"c1","start":8}, {"id":"c2","type":"midi","name":"","start":8,"length":4,"notes":[]}, ["/start","/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.duplicate", {"track":"bells","clip":"c1","start":8}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.duplicate", {"track":"bells","clip":"nope","start":0}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.duplicate", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.duplicate", { notAParam: 1 }, -32602)));
});

describe("clips.repeat", () => {
  test("example: Three more of a one-bar clip", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.repeat", {"track":"drums","clip":"c1","times":3}, {"clips":[{"id":"c2","type":"midi","name":"","muted":false,"lane":0,"start":4,"length":4,"notes":[]},{"id":"c3","type":"midi","name":"","muted":false,"lane":0,"start":8,"length":4,"notes":[]},{"id":"c4","type":"midi","name":"","muted":false,"lane":0,"start":12,"length":4,"notes":[]}]}, ["/clips/0/start","/clips/2/start","/clips/2/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.repeat", {"track":"drums","clip":"c1","times":3}, "clips.changed")));
  test("example: Fill three and a half bars after a one-bar clip", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectResult(s, "clips.repeat", {"track":"drums","clip":"c1","until":9}, {"clips":[{"id":"c2","type":"midi","name":"","muted":false,"lane":0,"start":4,"length":4,"notes":[]},{"id":"c3","type":"midi","name":"","muted":false,"lane":0,"start":8,"length":4,"notes":[]},{"id":"c4","type":"midi","name":"","muted":false,"lane":0,"start":12,"length":4,"notes":[]},{"id":"c5","type":"midi","name":"","muted":false,"lane":0,"start":16,"length":2,"notes":[]}]}, ["/clips/0/start","/clips/2/start","/clips/2/length","/clips/3/start","/clips/3/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectEvent(s, "clips.repeat", {"track":"drums","clip":"c1","until":9}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.repeat", {"track":"drums","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.repeat", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.repeat", { notAParam: 1 }, -32602)));
});

describe("clips.setLoop", () => {
  test("example: Loop the first bar", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setLoop", {"track":"bells","clip":"c1","loop":1}, {"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[],"loop":1}, ["/loop"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setLoop", {"track":"bells","clip":"c1","loop":1}, "clips.changed")));
  test("example: An audio clip at its own speed cannot loop", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectError(s, "clips.setLoop", {"track":"bells","clip":"c1","loop":1}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setLoop", {"track":"bells","clip":"nope","loop":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setLoop", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setLoop", { notAParam: 1 }, -32602)));
});

describe("clips.setPattern", () => {
  test("example: Kick and snare, turn about, over four quarters", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setPattern", {"track":"bells","clip":"c1","pattern":"bd sn bd sn","cycle":4}, {"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8},{"start":1,"length":1,"pitch":38,"velocity":0.8},{"start":2,"length":1,"pitch":36,"velocity":0.8},{"start":3,"length":1,"pitch":38,"velocity":0.8}],"loop":4,"pattern":{"text":"bd sn bd sn","cycle":4}}, ["/pattern","/loop"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setPattern", {"track":"bells","clip":"c1","pattern":"bd sn bd sn","cycle":4}, "clips.changed")));
  test("example: A pattern that cannot be read", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.setPattern", {"track":"bells","clip":"c1","pattern":"bd [sn"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setPattern", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setPattern", { notAParam: 1 }, -32602)));
});

describe("clips.setFades", () => {
  test("example: Fade a sample in and out", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.setFades", {"track":"bells","clip":"c1","fadeIn":0.01,"fadeOut":0.5}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"fadeIn":0.01,"fadeOut":0.5}, ["/fadeIn","/fadeOut"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.setFades", {"track":"bells","clip":"c1","fadeIn":0.01,"fadeOut":0.5}, "clips.changed")));
  test("example: MIDI clips have no fades", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.setFades", {"track":"bells","clip":"c1","fadeIn":1}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setFades", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setFades", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setFades", { notAParam: 1 }, -32602)));
});

describe("clips.crossfade", () => {
  test("example: Smooth a cut", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}},{"method":"clips.split","params":{"track":"bells","clip":"c1","at":0.5}}], (s) => expectResult(s, "clips.crossfade", {"track":"bells","clip":"c1","seconds":0.05}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"crossfade":0.05}, ["/crossfade"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}},{"method":"clips.split","params":{"track":"bells","clip":"c1","at":0.5}}], (s) => expectEvent(s, "clips.crossfade", {"track":"bells","clip":"c1","seconds":0.05}, "clips.changed")));
  test("example: Nothing follows the clip", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectError(s, "clips.crossfade", {"track":"bells","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.crossfade", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.crossfade", { notAParam: 1 }, -32602)));
});

describe("clips.setWarp", () => {
  test("example: Play the first half second over a whole quarter", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.setWarp", {"track":"bells","clip":"c1","markers":[{"quarter":0,"time":0},{"quarter":1,"time":0.25}]}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"warp":[{"quarter":0,"time":0},{"quarter":1,"time":0.25}]}, ["/warp"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.setWarp", {"track":"bells","clip":"c1","markers":[{"quarter":0,"time":0},{"quarter":1,"time":0.25}]}, "clips.changed")));
  test("example: Markers cannot cross", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectError(s, "clips.setWarp", {"track":"bells","clip":"c1","markers":[{"quarter":0,"time":0.5},{"quarter":1,"time":0.25}]}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setWarp", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setWarp", { notAParam: 1 }, -32602)));
});

describe("clips.warpToGrid", () => {
  test("example: A single bell has no hits to move", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectError(s, "clips.warpToGrid", {"track":"bells","clip":"c1"}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.warpToGrid", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.warpToGrid", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.warpToGrid", { notAParam: 1 }, -32602)));
});

describe("clips.setGain", () => {
  test("example: Halve a sample's level", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.setGain", {"track":"bells","clip":"c1","gain":0.5}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"gain":0.5}, ["/gain"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.setGain", {"track":"bells","clip":"c1","gain":0.5}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setGain", {"track":"bells","clip":"nope","gain":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setGain", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setGain", { notAParam: 1 }, -32602)));
});

describe("clips.setFollowTempo", () => {
  test("example: A sample recorded at 100 bpm", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.setFollowTempo", {"track":"bells","clip":"c1","on":true,"bpm":100}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"followTempo":{"bpm":100}}, ["/followTempo"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.setFollowTempo", {"track":"bells","clip":"c1","on":true,"bpm":100}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setFollowTempo", {"track":"bells","clip":"nope","on":true}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setFollowTempo", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setFollowTempo", { notAParam: 1 }, -32602)));
});

describe("clips.rename", () => {
  test("example: Name a clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.rename", {"track":"bells","clip":"c1","name":"Verse"}, {"id":"c1","type":"midi","name":"Verse","start":0,"length":4,"notes":[]}, ["/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.rename", {"track":"bells","clip":"c1","name":"Verse"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.rename", {"track":"bells","clip":"nope","name":"x"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.rename", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.rename", { notAParam: 1 }, -32602)));
});

describe("clips.setMuted", () => {
  test("example: Mute a clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setMuted", {"track":"bells","clip":"c1","muted":true}, {"id":"c1","type":"midi","name":"","muted":true,"lane":0,"start":0,"length":4,"notes":[]}, ["/muted"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setMuted", {"track":"bells","clip":"c1","muted":true}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setMuted", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setMuted", { notAParam: 1 }, -32602)));
});

describe("clips.setColour", () => {
  test("example: Colour a clip", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setColour", {"track":"bells","clip":"c1","colour":2}, {"id":"c1","type":"midi","name":"","muted":false,"lane":0,"colour":2,"start":0,"length":4,"notes":[]}, ["/colour"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setColour", {"track":"bells","clip":"c1","colour":2}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setColour", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setColour", { notAParam: 1 }, -32602)));
});

describe("clips.setLane", () => {
  test("example: Put a clip on the second lane", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setLane", {"track":"bells","clip":"c1","lane":1}, {"id":"c1","type":"midi","name":"","muted":false,"lane":1,"start":0,"length":4,"notes":[]}, ["/lane"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setLane", {"track":"bells","clip":"c1","lane":1}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setLane", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setLane", { notAParam: 1 }, -32602)));
});

describe("clips.comp", () => {
  test("example: Use the second take for quarters 1 to 3", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.comp", {"track":"bells","clip":"c2","start":1,"end":3}, {"clip":{"id":"c4","type":"midi","name":"","muted":false,"lane":0,"start":1,"length":2,"notes":[],"offset":1},"clips":[]}, ["/clip/start","/clip/length","/clip/muted"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}},{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.comp", {"track":"bells","clip":"c2","start":1,"end":3}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.comp", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.comp", { notAParam: 1 }, -32602)));
});

describe("clips.setEnvelope", () => {
  test("example: Duck the tail of a sample", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.setEnvelope", {"track":"bells","clip":"c1","envelope":[{"at":0.5,"gain":1},{"at":0,"gain":1},{"at":1,"gain":0.25}]}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"envelope":[{"at":0,"gain":1},{"at":0.5,"gain":1},{"at":1,"gain":0.25}]}, ["/envelope"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.setEnvelope", {"track":"bells","clip":"c1","envelope":[{"at":0.5,"gain":1},{"at":0,"gain":1},{"at":1,"gain":0.25}]}, "clips.changed")));
  test("example: MIDI clips have no envelope", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.setEnvelope", {"track":"bells","clip":"c1","envelope":[]}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setEnvelope", {"track":"bells","clip":"nope","envelope":[]}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setEnvelope", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setEnvelope", { notAParam: 1 }, -32602)));
});

describe("clips.reverse", () => {
  test("example: Reverse a sample", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.reverse", {"track":"bells","clip":"c1"}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"source":{"offset":0,"frames":76800,"length":76800,"sampleRate":48000,"channels":2}}, ["/source"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.reverse", {"track":"bells","clip":"c1"}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.reverse", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.reverse", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.reverse", { notAParam: 1 }, -32602)));
});

describe("clips.normalize", () => {
  test("example: Normalize to -1 dBFS", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.normalize", {"track":"bells","clip":"c1","peak":-1}, {"id":"c1","type":"audio","name":"","start":0,"length":0,"notes":[],"gain":1}, [])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.normalize", {"track":"bells","clip":"c1","peak":-1}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.normalize", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.normalize", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.normalize", { notAParam: 1 }, -32602)));
});

describe("clips.transients", () => {
  test("example: A single bell has no cut points after its start", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.transients", {"track":"bells","clip":"c1"}, {"transients":[]}, ["/transients"])));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.transients", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.transients", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.transients", { notAParam: 1 }, -32602)));
});

describe("clips.toMidi", () => {
  test("example: Turn a bell sample into its note on a new track", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.toMidi", {"track":"bells","clip":"c1"}, {"track":"t3","clip":{"id":"c2","type":"midi","name":"bell-c4","start":0,"length":2.4,"lane":0,"muted":false,"notes":[{"start":0,"length":2.34375,"pitch":60,"velocity":1}]},"notes":1}, ["/track","/notes","/clip/notes/0/pitch"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.toMidi", {"track":"bells","clip":"c1"}, "clips.changed")));
  test("emits tracks.changed", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectEvent(s, "clips.toMidi", {"track":"bells","clip":"c1"}, "tracks.changed")));
  test("example: A MIDI clip has no audio to listen to", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.toMidi", {"track":"bells","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.toMidi", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.toMidi", { notAParam: 1 }, -32602)));
});

describe("clips.toTracksByPitch", () => {
  test("example: A kick and a snare each get a track", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36},{"start":1,"length":0.5,"pitch":38},{"start":2,"length":0.5,"pitch":36},{"start":3,"length":0.5,"pitch":38}]}}], (s) => expectResult(s, "clips.toTracksByPitch", {"track":"drums","clip":"c1"}, {"tracks":["t4","t3"]}, ["/tracks"])));
  test("emits tracks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36},{"start":1,"length":0.5,"pitch":38},{"start":2,"length":0.5,"pitch":36},{"start":3,"length":0.5,"pitch":38}]}}], (s) => expectEvent(s, "clips.toTracksByPitch", {"track":"drums","clip":"c1"}, "tracks.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36},{"start":1,"length":0.5,"pitch":38},{"start":2,"length":0.5,"pitch":36},{"start":3,"length":0.5,"pitch":38}]}}], (s) => expectEvent(s, "clips.toTracksByPitch", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: One pitch is nothing to split", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4,"notes":[{"start":0,"length":0.5,"pitch":36}]}}], (s) => expectError(s, "clips.toTracksByPitch", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.toTracksByPitch", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.toTracksByPitch", { notAParam: 1 }, -32602)));
});

describe("clips.callAndAnswer", () => {
  test("example: Two bars become a bar each", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":0.5,"pitch":60},{"start":1,"length":0.5,"pitch":61},{"start":2,"length":0.5,"pitch":62},{"start":3,"length":0.5,"pitch":63},{"start":4,"length":0.5,"pitch":64},{"start":5,"length":0.5,"pitch":65},{"start":6,"length":0.5,"pitch":66},{"start":7,"length":0.5,"pitch":67}]}}], (s) => expectResult(s, "clips.callAndAnswer", {"track":"drums","clip":"c1"}, {"clip":{"id":"c2","lane":0,"length":8,"muted":false,"name":"drums answer","notes":[{"length":0.5,"pitch":64,"start":4,"velocity":0.8},{"length":0.5,"pitch":65,"start":5,"velocity":0.8},{"length":0.5,"pitch":66,"start":6,"velocity":0.8},{"length":0.5,"pitch":67,"start":7,"velocity":0.8}],"start":0,"type":"midi"},"track":"t3"}, ["/track","/clip/length"])));
  test("emits tracks.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":0.5,"pitch":60},{"start":1,"length":0.5,"pitch":61},{"start":2,"length":0.5,"pitch":62},{"start":3,"length":0.5,"pitch":63},{"start":4,"length":0.5,"pitch":64},{"start":5,"length":0.5,"pitch":65},{"start":6,"length":0.5,"pitch":66},{"start":7,"length":0.5,"pitch":67}]}}], (s) => expectEvent(s, "clips.callAndAnswer", {"track":"drums","clip":"c1"}, "tracks.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":0.5,"pitch":60},{"start":1,"length":0.5,"pitch":61},{"start":2,"length":0.5,"pitch":62},{"start":3,"length":0.5,"pitch":63},{"start":4,"length":0.5,"pitch":64},{"start":5,"length":0.5,"pitch":65},{"start":6,"length":0.5,"pitch":66},{"start":7,"length":0.5,"pitch":67}]}}], (s) => expectEvent(s, "clips.callAndAnswer", {"track":"drums","clip":"c1"}, "clips.changed")));
  test("example: One bar is nothing to trade", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":0.5,"pitch":60},{"start":1,"length":0.5,"pitch":61},{"start":2,"length":0.5,"pitch":62},{"start":3,"length":0.5,"pitch":63}]}}], (s) => expectError(s, "clips.callAndAnswer", {"track":"drums","clip":"c1"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.callAndAnswer", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.callAndAnswer", { notAParam: 1 }, -32602)));
});

describe("clips.fromLooper", () => {
  test("example: A slot without a Looper has no loop to keep", () => withServer([], (s) => expectError(s, "clips.fromLooper", {"track":"bells","slot":1}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.fromLooper", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.fromLooper", { notAParam: 1 }, -32602)));
});

describe("clips.slice", () => {
  test("example: Cut a clip into quarters", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.slice", {"track":"bells","clip":"c1","at":[3,1,2,7]}, {"clips":[{"id":"c1","type":"midi","name":"","start":0,"length":1,"notes":[]},{"id":"c2","type":"midi","name":"","start":1,"length":1,"notes":[],"offset":1},{"id":"c3","type":"midi","name":"","start":2,"length":1,"notes":[],"offset":2},{"id":"c4","type":"midi","name":"","start":3,"length":1,"notes":[],"offset":3}]}, ["/clips/3/start","/clips/3/offset"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.slice", {"track":"bells","clip":"c1","at":[3,1,2,7]}, "clips.changed")));
  test("example: Two bars become two clips", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8}}], (s) => expectResult(s, "clips.slice", {"track":"drums","clip":"c1","bars":true}, {"clips":[{"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[]},{"id":"c2","type":"midi","name":"","start":4,"length":4,"notes":[],"offset":4}]}, ["/clips/0/length","/clips/1/start","/clips/1/length"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8}}], (s) => expectEvent(s, "clips.slice", {"track":"drums","clip":"c1","bars":true}, "clips.changed")));
  test("example: A clip inside one bar has no bar line to cut at", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}}], (s) => expectError(s, "clips.slice", {"track":"drums","clip":"c1","bars":true}, 1004)));
  test("example: No position inside the clip is refused", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.slice", {"track":"bells","clip":"c1","at":[9]}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.slice", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.slice", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.slice", { notAParam: 1 }, -32602)));
});

describe("clips.peaks", () => {
  test("example: Four points of a bell", () => withServer([{"method":"clips.addAudio","params":{"track":"bells","file":"{repo}/modules/samples/bell-c4.wav","start":0}}], (s) => expectResult(s, "clips.peaks", {"track":"bells","clip":"c1","points":4}, {"from":0,"to":76800,"min":[0,0,0,0],"max":[0,0,0,0]}, ["/from","/to"])));
  test("example: MIDI clips have no waveform", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectError(s, "clips.peaks", {"track":"bells","clip":"c1"}, 1004)));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.peaks", {"track":"bells","clip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.peaks", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.peaks", { notAParam: 1 }, -32602)));
});

describe("ports.register", () => {
  test("example: Register a DMX port", () => withServer([], (s) => expectResult(s, "ports.register", {"id":"dmx","name":"DMX"}, {"id":"dmx","name":"DMX","rateHz":40,"latencyMs":0,"leadMs":120,"mirror":""}, ["/id","/rateHz"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "ports.register", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "ports.register", { notAParam: 1 }, -32602)));
});

describe("ports.unregister", () => {
  test("example: Remove the DMX port", () => withServer([{"method":"ports.register","params":{"id":"dmx"}}], (s) => expectResult(s, "ports.unregister", {"id":"dmx"}, {"removed":"dmx"}, ["/removed"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "ports.unregister", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "ports.unregister", { notAParam: 1 }, -32602)));
});

describe("ports.list", () => {
  test("example: No ports yet", () => withServer([], (s) => expectResult(s, "ports.list", {}, {"ports":[]}, ["/ports"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "ports.list", { notAParam: 1 }, -32602)));
});

describe("signals.registerType", () => {
  test("example: Offer a one-channel light", () => withServer([], (s) => expectResult(s, "signals.registerType", {"id":"org.example/light","name":"Light","port":"dmx","lanes":[{"id":"dim","name":"Dimmer","min":0,"max":255,"address":"1/1"}]}, {"id":"org.example/light","name":"Light","port":"dmx","loop":0,"lanes":[{"id":"dim","name":"Dimmer","kind":"curve","min":0,"max":255,"default":0,"address":"1/1","points":[],"cues":[]}]}, ["/id","/lanes/0/address"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "signals.registerType", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "signals.registerType", { notAParam: 1 }, -32602)));
});

describe("signals.listTypes", () => {
  test("example: No types yet", () => withServer([], (s) => expectResult(s, "signals.listTypes", {}, {"types":[]}, ["/types"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "signals.listTypes", { notAParam: 1 }, -32602)));
});

describe("signals.get", () => {
  test("example: Read a new signal track", () => withServer([{"method":"tracks.add","params":{"kind":"signal","name":"Lights"}}], (s) => expectResult(s, "signals.get", {"track":"t3"}, {"type":"","port":"","loop":0,"lanes":[{"id":"value","name":"Value","kind":"curve","min":0,"max":1,"default":0,"address":"","points":[],"cues":[]}]}, ["/lanes/0/id"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "signals.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "signals.get", { notAParam: 1 }, -32602)));
});

describe("signals.set", () => {
  test("example: Loop a 7/8 bar on the DMX port", () => withServer([{"method":"tracks.add","params":{"kind":"signal","name":"Lights"}}], (s) => expectResult(s, "signals.set", {"track":"t3","port":"dmx","loop":3.5}, {"type":"","port":"dmx","loop":3.5,"lanes":[{"id":"value","name":"Value","kind":"curve","min":0,"max":1,"default":0,"address":"","points":[],"cues":[]}]}, ["/port","/loop"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"signal","name":"Lights"}}], (s) => expectEvent(s, "signals.set", {"track":"t3","port":"dmx","loop":3.5}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "signals.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "signals.set", { notAParam: 1 }, -32602)));
});

describe("signals.setLane", () => {
  test("example: Fade up over a bar", () => withServer([{"method":"tracks.add","params":{"kind":"signal","name":"Lights"}}], (s) => expectResult(s, "signals.setLane", {"track":"t3","lane":{"id":"value","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}]}}, {"id":"value","name":"value","kind":"curve","min":0,"max":1,"default":0,"address":"","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}],"cues":[]}, ["/points/1/value"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"signal","name":"Lights"}}], (s) => expectEvent(s, "signals.setLane", {"track":"t3","lane":{"id":"value","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}]}}, "clips.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "signals.setLane", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "signals.setLane", { notAParam: 1 }, -32602)));
});

describe("project.preload", () => {
  test("example: Preload the next song", () => withServer([{"method":"project.save","params":{"folder":"{tmp}/next-song"}}], (s) => expectResult(s, "project.preload", {"path":"{tmp}/next-song"}, {"path":"{tmp}/next-song","ready":true,"slots":0,"slotsReady":0,"audioFiles":0,"errors":[]}, ["/path","/audioFiles"])));
  test("emits show.changed", () => withServer([{"method":"project.save","params":{"folder":"{tmp}/next-song"}}], (s) => expectEvent(s, "project.preload", {"path":"{tmp}/next-song"}, "show.changed")));
  test("example: A missing project", () => withServer([], (s) => expectError(s, "project.preload", {"path":"{tmp}/no-such-song"}, 1006)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "project.preload", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.preload", { notAParam: 1 }, -32602)));
});

describe("show.get", () => {
  test("example: Read the show state", () => withServer([], (s) => expectResult(s, "show.get", {}, {"safe":false,"preload":null}, ["/safe","/preload"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "show.get", { notAParam: 1 }, -32602)));
});

describe("show.set", () => {
  test("example: Lock the show", () => withServer([], (s) => expectResult(s, "show.set", {"safe":true}, {"safe":true,"preload":null}, ["/safe"])));
  test("emits show.changed", () => withServer([], (s) => expectEvent(s, "show.set", {"safe":true}, "show.changed")));
  test("over OSC: Lock the show", () => withServer([], (s) => expectOscAccepted(s, "show.set", [true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "show.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "show.set", { notAParam: 1 }, -32602)));
});

describe("bus.post", () => {
  test("example: Ask a setlist for its state", () => withServer([], (s) => expectResult(s, "bus.post", {"topic":"org.example.demo","data":{"want":"state"}}, {"delivered":1}, [])));
  test("emits bus.message", () => withServer([], (s) => expectEvent(s, "bus.post", {"topic":"org.example.demo","data":{"want":"state"}}, "bus.message")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "bus.post", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "bus.post", { notAParam: 1 }, -32602)));
});

describe("clips.setControls", () => {
  test("example: A mod wheel swell", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectResult(s, "clips.setControls", {"track":"bells","clip":"c1","controls":[{"start":0,"cc":1,"value":0},{"start":2,"cc":1,"value":1},{"start":1,"cc":128,"value":0.5}]}, {"id":"c1","type":"midi","name":"","start":0,"length":4,"notes":[],"controls":[{"start":0,"cc":1,"value":0},{"start":1,"cc":128,"value":0.5},{"start":2,"cc":1,"value":1}]}, ["/controls"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"bells","start":0,"length":4}}], (s) => expectEvent(s, "clips.setControls", {"track":"bells","clip":"c1","controls":[{"start":0,"cc":1,"value":0},{"start":2,"cc":1,"value":1},{"start":1,"cc":128,"value":0.5}]}, "clips.changed")));
  test("example: An unknown clip is not found", () => withServer([], (s) => expectError(s, "clips.setControls", {"track":"bells","clip":"nope","controls":[]}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "clips.setControls", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "clips.setControls", { notAParam: 1 }, -32602)));
});

describe("markers.list", () => {
  test("example: No markers yet", () => withServer([], (s) => expectResult(s, "markers.list", {}, {"markers":[]}, ["/markers"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.list", { notAParam: 1 }, -32602)));
});

describe("markers.add", () => {
  test("example: Mark the chorus", () => withServer([], (s) => expectResult(s, "markers.add", {"seconds":32,"name":"Chorus"}, {"id":"m1","name":"Chorus","seconds":32,"colour":null,"end":null}, ["/name","/seconds"])));
  test("emits markers.changed", () => withServer([], (s) => expectEvent(s, "markers.add", {"seconds":32,"name":"Chorus"}, "markers.changed")));
  test("example: Unnamed markers get letters", () => withServer([], (s) => expectResult(s, "markers.add", {"seconds":8}, {"id":"m1","name":"A","seconds":8,"colour":null,"end":null}, ["/name"])));
  test("emits markers.changed", () => withServer([], (s) => expectEvent(s, "markers.add", {"seconds":8}, "markers.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.add", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.add", { notAParam: 1 }, -32602)));
});

describe("markers.writeForm", () => {
  test("example: A short song at 120 BPM in 4/4", () => withServer([], (s) => expectResult(s, "markers.writeForm", {"text":"Intro 2 | Verse 4 | Chorus 4 | Verse 4"}, {"clock":"a","markers":[{"id":"m1","name":"Intro","seconds":0,"colour":0,"end":null},{"id":"m2","name":"Verse","seconds":4,"colour":1,"end":null},{"id":"m3","name":"Chorus","seconds":12,"colour":2,"end":null},{"id":"m4","name":"Verse","seconds":20,"colour":1,"end":null},{"id":"m5","name":"End","seconds":28,"colour":null,"end":null}]}, ["/markers/1/seconds","/markers/2/name","/markers/3/colour","/markers/4/seconds","/markers/4/name"])));
  test("emits markers.changed", () => withServer([], (s) => expectEvent(s, "markers.writeForm", {"text":"Intro 2 | Verse 4 | Chorus 4 | Verse 4"}, "markers.changed")));
  test("example: Text with no section in it is refused", () => withServer([], (s) => expectError(s, "markers.writeForm", {"text":" | "}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.writeForm", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.writeForm", { notAParam: 1 }, -32602)));
});

describe("markers.fromClips", () => {
  test("example: The bells come in at bar 3", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60}]}},{"method":"clips.addMidi","params":{"track":"t3","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":64}]}}], (s) => expectResult(s, "markers.fromClips", {}, {"clock":"a","markers":[{"id":"m1","name":"A","seconds":0,"colour":0,"end":null},{"id":"m2","name":"B","seconds":4,"colour":1,"end":null}]}, ["/markers/0/name","/markers/1/seconds","/markers/1/name","/markers/1/colour"])));
  test("emits markers.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60}]}},{"method":"clips.addMidi","params":{"track":"t3","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":64}]}}], (s) => expectEvent(s, "markers.fromClips", {}, "markers.changed")));
  test("example: A song with nothing on it is refused", () => withServer([], (s) => expectError(s, "markers.fromClips", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.fromClips", { notAParam: 1 }, -32602)));
});

describe("markers.nameByParts", () => {
  test("example: The drums alone, then everyone", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60}]}},{"method":"clips.addMidi","params":{"track":"t3","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":64}]}},{"method":"markers.fromClips","params":{}}], (s) => expectResult(s, "markers.nameByParts", {}, {"clock":"a","markers":[{"colour":0,"end":null,"id":"m1","name":"Intro","seconds":0},{"colour":2,"end":null,"id":"m2","name":"Chorus","seconds":4}]}, ["/markers/0/name","/markers/1/name"])));
  test("emits markers.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60}]}},{"method":"clips.addMidi","params":{"track":"t3","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":64}]}},{"method":"markers.fromClips","params":{}}], (s) => expectEvent(s, "markers.nameByParts", {}, "markers.changed")));
  test("example: A song without sections is refused", () => withServer([], (s) => expectError(s, "markers.nameByParts", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.nameByParts", { notAParam: 1 }, -32602)));
});

describe("markers.form", () => {
  test("example: Two sections and an End marker at 120 BPM in 4/4", () => withServer([{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":10,"name":"Chorus"}},{"method":"markers.add","params":{"seconds":26,"name":"End"}}], (s) => expectResult(s, "markers.form", {}, {"clock":"a","text":"Verse 4 | Chorus 8","at":2}, ["/clock","/text","/at"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.form", { notAParam: 1 }, -32602)));
});

describe("markers.outline", () => {
  test("example: A verse and a chorus", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C Am | F G"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.outline", {}, {"clock":"a","sections":[{"bar":1,"bars":2,"chords":"C Am | F G","from":0,"marker":"m1","name":"Verse","to":4,"tracks":["drums"]},{"bar":3,"bars":2,"chords":"G | G","from":4,"marker":"m2","name":"Chorus","to":8,"tracks":["drums"]}],"text":"Verse: bars 1 to 2. C Am | F G. drums.\nChorus: bars 3 to 4. G | G. drums."}, ["/text"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.outline", { notAParam: 1 }, -32602)));
});

describe("markers.update", () => {
  test("example: Move a marker", () => withServer([{"method":"markers.add","params":{"seconds":32,"name":"Chorus"}}], (s) => expectResult(s, "markers.update", {"id":"m1","seconds":40}, {"id":"m1","name":"Chorus","seconds":40,"colour":null,"end":null}, ["/seconds","/name"])));
  test("emits markers.changed", () => withServer([{"method":"markers.add","params":{"seconds":32,"name":"Chorus"}}], (s) => expectEvent(s, "markers.update", {"id":"m1","seconds":40}, "markers.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.update", {"id":"nope","name":"x"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.update", { notAParam: 1 }, -32602)));
});

describe("markers.remove", () => {
  test("example: Remove a marker", () => withServer([{"method":"markers.add","params":{"seconds":4}}], (s) => expectResult(s, "markers.remove", {"id":"m1"}, {"removed":"m1"}, ["/removed"])));
  test("emits markers.changed", () => withServer([{"method":"markers.add","params":{"seconds":4}}], (s) => expectEvent(s, "markers.remove", {"id":"m1"}, "markers.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.remove", { notAParam: 1 }, -32602)));
});

describe("markers.duplicateSection", () => {
  test("example: The verse twice", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.duplicateSection", {"id":"m1"}, {"marker":{"id":"m3","name":"Verse","seconds":4,"colour":null,"end":null},"from":2,"length":2}, ["/marker/name","/marker/seconds","/from","/length"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.duplicateSection", {"id":"m1"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.duplicateSection", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.duplicateSection", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.duplicateSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.duplicateSection", { notAParam: 1 }, -32602)));
});

describe("markers.fillSections", () => {
  test("example: Every verse like the first", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":4,"length":4}},{"method":"clips.addMidi","params":{"track":"drums","start":16,"length":8}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}},{"method":"markers.add","params":{"seconds":6,"name":"Verse"}}], (s) => expectResult(s, "markers.fillSections", {"id":"m1"}, {"sections":1,"marker":{"id":"m1","name":"Verse","seconds":2,"colour":null,"end":null}}, ["/sections","/marker/name","/marker/seconds"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":4,"length":4}},{"method":"clips.addMidi","params":{"track":"drums","start":16,"length":8}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}},{"method":"markers.add","params":{"seconds":6,"name":"Verse"}}], (s) => expectEvent(s, "markers.fillSections", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.fillSections", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.fillSections", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.fillSections", { notAParam: 1 }, -32602)));
});

describe("markers.transposeSection", () => {
  test("example: The second half of a clip up a tone", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.transposeSection", {"id":"m1","semitones":2}, {"clips":1,"marker":{"id":"m1","name":"Chorus","seconds":2,"colour":null,"end":null}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.transposeSection", {"id":"m1","semitones":2}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.transposeSection", {"id":"m9","semitones":2}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.transposeSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.transposeSection", { notAParam: 1 }, -32602)));
});

describe("markers.fadeSection", () => {
  test("example: Fade out from the chorus to the end", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.fadeSection", {"id":"m1"}, {"strips":1,"marker":{"id":"m1","name":"Chorus","seconds":2,"colour":null,"end":null}}, ["/strips","/marker/name"])));
  test("emits mixer.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.fadeSection", {"id":"m1"}, "mixer.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.fadeSection", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.fadeSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.fadeSection", { notAParam: 1 }, -32602)));
});

describe("markers.fadeOutEnding", () => {
  test("example: The chorus once more, fading", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.fadeOutEnding", {}, {"marker":{"colour":null,"end":null,"id":"m2","name":"Chorus","seconds":4},"strips":1}, ["/strips","/marker/name","/marker/seconds"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.fadeOutEnding", {}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.fadeOutEnding", {}, "markers.changed")));
  test("emits mixer.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.fadeOutEnding", {}, "mixer.changed")));
  test("example: A song without markers is refused", () => withServer([], (s) => expectError(s, "markers.fadeOutEnding", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.fadeOutEnding", { notAParam: 1 }, -32602)));
});

describe("markers.repeatLifted", () => {
  test("example: The chorus once more, a tone up", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}},{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"}]}}], (s) => expectResult(s, "markers.repeatLifted", {}, {"clips":1,"marker":{"colour":null,"end":null,"id":"m2","name":"Chorus","seconds":4}}, ["/clips","/marker/name","/marker/seconds"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}},{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"}]}}], (s) => expectEvent(s, "markers.repeatLifted", {}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}},{"method":"clocks.setChords","params":{"clock":"a","chords":[{"at":0,"root":0,"type":"maj"}]}}], (s) => expectEvent(s, "markers.repeatLifted", {}, "markers.changed")));
  test("example: Without a section named for a chorus it is refused", () => withServer([], (s) => expectError(s, "markers.repeatLifted", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.repeatLifted", { notAParam: 1 }, -32602)));
});

describe("markers.addIntro", () => {
  test("example: Two bars of intro without the drums", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}}], (s) => expectResult(s, "markers.addIntro", {"bars":2}, {"marker":{"colour":0,"end":null,"id":"m2","name":"Intro","seconds":0},"out":["t3"]}, ["/marker/name","/out"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}}], (s) => expectEvent(s, "markers.addIntro", {"bars":2}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}}], (s) => expectEvent(s, "markers.addIntro", {"bars":2}, "markers.changed")));
  test("example: A song that already starts with an intro is left alone", () => withServer([{"method":"markers.add","params":{"seconds":0,"name":"Intro"}}], (s) => expectError(s, "markers.addIntro", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.addIntro", { notAParam: 1 }, -32602)));
});

describe("markers.addBridge", () => {
  test("example: Four bars before the chorus", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.addBridge", {"bars":4}, {"chords":"vi | IV | ii | V","clips":[{"clip":{"id":"c2","lane":0,"length":16,"loop":4,"muted":false,"name":"Backbeat","notes":[{"length":1,"pitch":36,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0.5,"velocity":0.8},{"length":1,"pitch":38,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1.5,"velocity":0.8},{"length":0.5,"pitch":36,"start":2,"velocity":0.8},{"length":0.5,"pitch":42,"start":2,"velocity":0.8},{"length":0.5,"pitch":36,"start":2.5,"velocity":0.8},{"length":0.5,"pitch":42,"start":2.5,"velocity":0.8},{"length":1,"pitch":38,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3.5,"velocity":0.8}],"pattern":{"cycle":4,"text":"bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"},"start":8,"type":"midi"},"part":"beat","track":"drums"}],"marker":{"colour":null,"end":null,"id":"m2","name":"Bridge","seconds":4}}, ["/marker/name","/marker/seconds","/chords"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addBridge", {"bars":4}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addBridge", {"bars":4}, "markers.changed")));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addBridge", {"bars":4}, "clocks.changed")));
  test("example: Without a section named for a chorus it is refused", () => withServer([], (s) => expectError(s, "markers.addBridge", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.addBridge", { notAParam: 1 }, -32602)));
});

describe("markers.addPreChorus", () => {
  test("example: Two bars into the chorus", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.addPreChorus", {"bars":2}, {"chords":"IV | V","clips":[{"clip":{"id":"c2","lane":0,"length":8,"loop":4,"muted":false,"name":"Backbeat","notes":[{"length":1,"pitch":36,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0.5,"velocity":0.8},{"length":1,"pitch":38,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1.5,"velocity":0.8},{"length":0.5,"pitch":36,"start":2,"velocity":0.8},{"length":0.5,"pitch":42,"start":2,"velocity":0.8},{"length":0.5,"pitch":36,"start":2.5,"velocity":0.8},{"length":0.5,"pitch":42,"start":2.5,"velocity":0.8},{"length":1,"pitch":38,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3.5,"velocity":0.8}],"pattern":{"cycle":4,"text":"bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"},"start":8,"type":"midi"},"part":"beat","track":"drums"}],"markers":[{"colour":null,"end":null,"id":"m2","name":"Pre-chorus","seconds":4}]}, ["/marker/name","/marker/seconds","/chords"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addPreChorus", {"bars":2}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addPreChorus", {"bars":2}, "markers.changed")));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"bells","start":8,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addPreChorus", {"bars":2}, "clocks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.addPreChorus", { notAParam: 1 }, -32602)));
});

describe("markers.addSolo", () => {
  test("example: A solo over the verse's two bars", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.addSolo", {}, {"chords":"C | F","clips":[{"clip":{"id":"c1","lane":0,"length":8,"loop":4,"muted":false,"name":"Backbeat","notes":[{"length":1,"pitch":36,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0,"velocity":0.8},{"length":0.5,"pitch":42,"start":0.5,"velocity":0.8},{"length":1,"pitch":38,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1,"velocity":0.8},{"length":0.5,"pitch":42,"start":1.5,"velocity":0.8},{"length":0.5,"pitch":36,"start":2,"velocity":0.8},{"length":0.5,"pitch":42,"start":2,"velocity":0.8},{"length":0.5,"pitch":36,"start":2.5,"velocity":0.8},{"length":0.5,"pitch":42,"start":2.5,"velocity":0.8},{"length":1,"pitch":38,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3,"velocity":0.8},{"length":0.5,"pitch":42,"start":3.5,"velocity":0.8}],"pattern":{"cycle":4,"text":"bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"},"start":8,"type":"midi"},"part":"beat","track":"drums"}],"marker":{"colour":null,"end":null,"id":"m3","name":"Solo","seconds":4}}, ["/marker/name","/marker/seconds","/chords"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addSolo", {}, "clips.changed")));
  test("emits markers.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addSolo", {}, "markers.changed")));
  test("emits clocks.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.addSolo", {}, "clocks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.addSolo", { notAParam: 1 }, -32602)));
});

describe("markers.solo", () => {
  test("example: The first track takes a solo over the verse", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F | G | C"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.solo", {"id":"m1","track":"drums"}, {"clip":{"id":"c1","lane":0,"length":8,"muted":false,"name":"Solo","notes":[{"length":0.4375,"pitch":76,"start":0,"velocity":0.8},{"length":0.5,"pitch":72,"start":0.5,"velocity":0.65},{"length":0.9375,"pitch":72,"start":1,"velocity":0.8},{"length":0.5,"pitch":67,"start":2,"velocity":0.65},{"length":0.5,"pitch":72,"start":2.5,"velocity":0.65},{"length":0.4375,"pitch":72,"start":3,"velocity":0.8},{"length":0.5,"pitch":67,"start":3.5,"velocity":0.65},{"length":0.4375,"pitch":69,"start":4,"velocity":0.8},{"length":0.5,"pitch":72,"start":4.5,"velocity":0.65},{"length":0.5,"pitch":77,"start":5,"velocity":0.65},{"length":0.5,"pitch":81,"start":5.5,"velocity":0.65},{"length":0.4375,"pitch":84,"start":6,"velocity":0.8},{"length":0.5,"pitch":84,"start":6.5,"velocity":0.65},{"length":0.9375,"pitch":84,"start":7,"velocity":0.8}],"start":0,"type":"midi"},"marker":{"colour":null,"end":null,"id":"m1","name":"Verse","seconds":0},"rests":[],"track":"drums"}, ["/track","/clip/name","/rests","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"C | F | G | C"}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.solo", {"id":"m1","track":"drums"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.solo", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.solo", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.solo", { notAParam: 1 }, -32602)));
});

describe("markers.muteTrack", () => {
  test("example: No drums in the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.muteTrack", {"id":"m1","track":"drums"}, {"clips":1,"marker":{"id":"m1","name":"Chorus","seconds":2,"colour":null,"end":null}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.muteTrack", {"id":"m1","track":"drums"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.muteTrack", {"id":"m9","track":"drums"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.muteTrack", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.muteTrack", { notAParam: 1 }, -32602)));
});

describe("markers.breakDown", () => {
  test("example: The chorus without its drums", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.breakDown", {"id":"m1","keep":"noDrums"}, {"clips":1,"marker":{"id":"m1","name":"Chorus","seconds":2,"colour":null,"end":null}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.breakDown", {"id":"m1","keep":"noDrums"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.breakDown", {"id":"m9","keep":"drums"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.breakDown", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.breakDown", { notAParam: 1 }, -32602)));
});

describe("markers.stagger", () => {
  test("example: The other part waits two bars for the kit", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":0,"name":"Intro"}}], (s) => expectResult(s, "markers.stagger", {"id":"m1","direction":"in"}, {"clips":1,"marker":{"colour":null,"end":null,"id":"m1","name":"Intro","seconds":0}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":0,"name":"Intro"}}], (s) => expectEvent(s, "markers.stagger", {"id":"m1","direction":"in"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.stagger", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.stagger", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.stagger", { notAParam: 1 }, -32602)));
});

describe("markers.drumFeel", () => {
  test("example: The chorus in half time", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":5,"length":0.25,"pitch":38}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.drumFeel", {"id":"m1","feel":"half"}, {"clips":1,"marker":{"id":"m1","name":"Chorus","seconds":2,"colour":null,"end":null}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":5,"length":0.25,"pitch":38}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.drumFeel", {"id":"m1","feel":"half"}, "clips.changed")));
  test("example: A verse with only the kick and snare", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":4.5,"length":0.25,"pitch":42},{"start":5,"length":0.25,"pitch":38},{"start":5.5,"length":0.25,"pitch":42}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.drumFeel", {"id":"m1","feel":"simple"}, {"clips":1,"marker":{"colour":null,"end":null,"id":"m1","name":"Chorus","seconds":2}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":4.5,"length":0.25,"pitch":42},{"start":5,"length":0.25,"pitch":38},{"start":5.5,"length":0.25,"pitch":42}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.drumFeel", {"id":"m1","feel":"simple"}, "clips.changed")));
  test("example: A chorus with the hats on the ride", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":4.5,"length":0.25,"pitch":42},{"start":5,"length":0.25,"pitch":38},{"start":5.5,"length":0.25,"pitch":42}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.drumFeel", {"id":"m1","feel":"ride"}, {"clips":1,"marker":{"colour":null,"end":null,"id":"m1","name":"Chorus","seconds":2}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":8,"notes":[{"start":4,"length":0.25,"pitch":36},{"start":4.5,"length":0.25,"pitch":42},{"start":5,"length":0.25,"pitch":38},{"start":5.5,"length":0.25,"pitch":42}]}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":8,"notes":[{"start":0,"length":4,"pitch":60}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.drumFeel", {"id":"m1","feel":"ride"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.drumFeel", {"id":"m9","feel":"half"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.drumFeel", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.drumFeel", { notAParam: 1 }, -32602)));
});

describe("markers.removeSection", () => {
  test("example: Take the verse out", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.removeSection", {"id":"m1"}, {"removed":"m1","from":2,"length":2}, ["/removed","/from","/length"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.removeSection", {"id":"m1"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.removeSection", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.removeSection", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.removeSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.removeSection", { notAParam: 1 }, -32602)));
});

describe("markers.moveSection", () => {
  test("example: Put the verse after the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.moveSection", {"id":"m1"}, {"marker":{"id":"m1","seconds":6,"name":"Verse","colour":null,"end":null}}, ["/marker/id","/marker/seconds","/marker/name"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.moveSection", {"id":"m1"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.moveSection", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.moveSection", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.moveSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.moveSection", { notAParam: 1 }, -32602)));
});

describe("markers.resizeSection", () => {
  test("example: Play the verse twice", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.resizeSection", {"id":"m1"}, {"marker":{"id":"m1","seconds":2,"name":"Verse","colour":null,"end":null},"from":2,"length":4}, ["/marker/id","/marker/seconds","/from","/length"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.resizeSection", {"id":"m1"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.resizeSection", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.resizeSection", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.resizeSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.resizeSection", { notAParam: 1 }, -32602)));
});

describe("markers.insertSection", () => {
  test("example: Two bars for a bridge before the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.insertSection", {"before":"m2","bars":2,"name":"Bridge"}, {"marker":{"id":"m3","seconds":4,"name":"Bridge","colour":null,"end":null},"from":4,"length":4}, ["/marker/seconds","/marker/name","/from","/length"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.insertSection", {"before":"m2","bars":2,"name":"Bridge"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.insertSection", {"before":"m2","bars":2,"name":"Bridge"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.insertSection", {"before":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.insertSection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.insertSection", { notAParam: 1 }, -32602)));
});

describe("markers.breakBefore", () => {
  test("example: A bar of silence before the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.breakBefore", {"id":"m2"}, {"removed":1,"marker":{"id":"m2","seconds":4,"name":"Chorus","colour":null,"end":null}}, ["/removed","/marker/seconds","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.breakBefore", {"id":"m2"}, "clips.changed")));
  test("example: A stop: beat one, then silence, before the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.breakBefore", {"id":"m2","length":"stop"}, {"marker":{"colour":null,"end":null,"id":"m2","name":"Chorus","seconds":4},"removed":1}, ["/removed","/marker/seconds","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.breakBefore", {"id":"m2","length":"stop"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.breakBefore", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.breakBefore", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.breakBefore", { notAParam: 1 }, -32602)));
});

describe("markers.fillBefore", () => {
  test("example: A tom run into the chorus", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.fillBefore", {"id":"m1","fill":"tomRun"}, {"clips":[{"id":"c4","lane":0,"length":4,"loop":4,"muted":false,"name":"Kit","notes":[{"length":1,"pitch":36,"start":0,"velocity":0.8},{"length":0.3333333333333333,"pitch":42,"start":0,"velocity":0.8},{"length":0.3333333333333333,"pitch":42,"start":0.3333333333333333,"velocity":0.8},{"length":0.33333333333333337,"pitch":42,"start":0.6666666666666666,"velocity":0.8},{"length":0.33333333333333326,"pitch":42,"start":1,"velocity":0.8},{"length":0.25,"pitch":50,"start":2,"velocity":0.8},{"length":0.25,"pitch":50,"start":2.25,"velocity":0.8},{"length":0.25,"pitch":47,"start":2.5,"velocity":0.8},{"length":0.25,"pitch":47,"start":2.75,"velocity":0.8},{"length":0.25,"pitch":45,"start":3,"velocity":0.8},{"length":0.25,"pitch":45,"start":3.25,"velocity":0.8},{"length":0.25,"pitch":45,"start":3.5,"velocity":0.8},{"length":0.25,"pitch":45,"start":3.75,"velocity":0.8}],"pattern":{"cycle":4,"text":"bd ~ ~ ~, hh*4 ~ ~, ~ ~ [ht ht mt mt] [lt lt lt lt]"},"start":4,"type":"midi"}],"track":"t3"}, ["/track","/clips/0/start","/clips/0/length","/clips/0/pattern"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.fillBefore", {"id":"m1","fill":"tomRun"}, "clips.changed")));
  test("example: Without a drum track it is refused", () => withServer([{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectError(s, "markers.fillBefore", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.fillBefore", { notAParam: 1 }, -32602)));
});

describe("markers.crash", () => {
  test("example: A crash where the chorus starts", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":8,"length":0.5,"pitch":36,"velocity":0.7}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.crash", {"id":"m1"}, {"clips":[{"id":"c4","lane":0,"length":1,"muted":false,"name":"Crash","notes":[{"length":0.5,"pitch":36,"start":0,"velocity":0.7},{"length":1,"pitch":49,"start":0,"velocity":0.8}],"start":8,"type":"midi"}],"track":"t3"}, ["/track","/clips/0/start","/clips/0/length","/clips/0/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":8,"length":0.5,"pitch":36,"velocity":0.7}]}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.crash", {"id":"m1"}, "clips.changed")));
  test("example: Without a drum track it is refused", () => withServer([{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectError(s, "markers.crash", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.crash", { notAParam: 1 }, -32602)));
});

describe("markers.turnaround", () => {
  test("example: G7 before a chorus on C", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"Am | F | C | C"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.turnaround", {"id":"m1"}, {"at":4,"chord":"G7","marker":{"colour":null,"end":null,"id":"m1","name":"Chorus","seconds":4},"notes":0}, ["/chord","/at","/notes"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.writeChords","params":{"clock":"a","text":"Am | F | C | C"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.turnaround", {"id":"m1"}, "clocks.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.turnaround", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.turnaround", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.turnaround", { notAParam: 1 }, -32602)));
});

describe("markers.setChords", () => {
  test("example: A chorus on IV I V vi", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.writeChords","params":{"clock":"a","text":"C | G | Am | F | C | G | Am | F"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":32}},{"method":"markers.add","params":{"seconds":8,"name":"Chorus"}}], (s) => expectResult(s, "markers.setChords", {"id":"m1","chords":"IV | I | V | vi"}, {"chords":"IV | I | V | vi","marker":{"colour":null,"end":null,"id":"m1","name":"Chorus","seconds":8},"notes":0}, ["/chords","/notes"])));
  test("emits clocks.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clocks.writeChords","params":{"clock":"a","text":"C | G | Am | F | C | G | Am | F"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":32}},{"method":"markers.add","params":{"seconds":8,"name":"Chorus"}}], (s) => expectEvent(s, "markers.setChords", {"id":"m1","chords":"IV | I | V | vi"}, "clocks.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.setChords", {"id":"m9","chords":"C"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.setChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.setChords", { notAParam: 1 }, -32602)));
});

describe("markers.pickup", () => {
  test("example: Walk up to the chorus's first note", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"drums","start":4,"length":4,"notes":[{"start":0,"length":2,"pitch":67,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectResult(s, "markers.pickup", {"id":"m1","track":"drums"}, {"clip":{"id":"c2","lane":0,"length":1.5,"muted":false,"name":"Pickup","notes":[{"length":0.5,"pitch":62,"start":0,"velocity":0.56},{"length":0.5,"pitch":64,"start":0.5,"velocity":0.64},{"length":0.5,"pitch":65,"start":1,"velocity":0.72}],"start":2.5,"type":"midi"},"marker":{"colour":null,"end":null,"id":"m1","name":"Chorus","seconds":2},"track":"drums"}, ["/track","/clip/name","/clip/start","/clip/notes/0/pitch","/clip/notes/2/pitch"])));
  test("emits clips.changed", () => withServer([{"method":"clocks.setKey","params":{"clock":"a","root":0,"scale":"major"}},{"method":"clips.addMidi","params":{"track":"drums","start":4,"length":4,"notes":[{"start":0,"length":2,"pitch":67,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Chorus"}}], (s) => expectEvent(s, "markers.pickup", {"id":"m1","track":"drums"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.pickup", {"id":"m9","track":"drums"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.pickup", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.pickup", { notAParam: 1 }, -32602)));
});

describe("markers.buildInto", () => {
  test("example: The bar before the chorus grows louder", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.buildInto", {"id":"m2"}, {"marker":{"colour":null,"end":null,"id":"m2","name":"Chorus","seconds":4},"notes":8}, ["/notes","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.buildInto", {"id":"m2"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.buildInto", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.buildInto", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.buildInto", { notAParam: 1 }, -32602)));
});

describe("markers.scaleVelocities", () => {
  test("example: The verse plays softer", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.scaleVelocities", {"id":"m1","factor":0.8}, {"marker":{"colour":null,"end":null,"id":"m1","name":"Verse","seconds":2},"notes":8}, ["/notes","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.scaleVelocities", {"id":"m1","factor":0.8}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.scaleVelocities", {"id":"m9","factor":0.8}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.scaleVelocities", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.scaleVelocities", { notAParam: 1 }, -32602)));
});

describe("markers.doubleOctave", () => {
  test("example: The verse's notes get their octave above", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.doubleOctave", {"id":"m1"}, {"marker":{"colour":null,"end":null,"id":"m1","name":"Verse","seconds":2},"notes":8}, ["/notes","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":0.5,"pitch":60,"velocity":0.8},{"start":0.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":1,"length":0.5,"pitch":60,"velocity":0.8},{"start":1.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":2,"length":0.5,"pitch":60,"velocity":0.8},{"start":2.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":3,"length":0.5,"pitch":60,"velocity":0.8},{"start":3.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":4,"length":0.5,"pitch":60,"velocity":0.8},{"start":4.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5,"length":0.5,"pitch":60,"velocity":0.8},{"start":5.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":6,"length":0.5,"pitch":60,"velocity":0.8},{"start":6.5,"length":0.5,"pitch":60,"velocity":0.8},{"start":7,"length":0.5,"pitch":60,"velocity":0.8},{"start":7.5,"length":0.5,"pitch":60,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.doubleOctave", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.doubleOctave", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.doubleOctave", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.doubleOctave", { notAParam: 1 }, -32602)));
});

describe("markers.swapParts", () => {
  test("example: A new keys track takes the first track's line for the verse", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":62,"velocity":0.8},{"start":8,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.swapParts", {"id":"m1","track":"drums","with":"t3"}, {"clips":1,"marker":{"colour":null,"end":null,"id":"m1","name":"Verse","seconds":2}}, ["/clips","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":4,"length":1,"pitch":62,"velocity":0.8},{"start":8,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.swapParts", {"id":"m1","track":"drums","with":"t3"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}}], (s) => expectError(s, "markers.swapParts", {"id":"m9","track":"drums","with":"t3"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.swapParts", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.swapParts", { notAParam: 1 }, -32602)));
});

describe("markers.turnChords", () => {
  test("example: The verse's chord one inversion higher", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":4,"length":4,"pitch":60},{"start":4,"length":4,"pitch":64},{"start":4,"length":4,"pitch":67}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.turnChords", {"id":"m1"}, {"marker":{"colour":null,"end":null,"id":"m1","name":"Verse","seconds":2},"notes":1}, ["/notes","/marker/name"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":4,"length":4,"pitch":60},{"start":4,"length":4,"pitch":64},{"start":4,"length":4,"pitch":67}]}},{"method":"markers.add","params":{"seconds":2,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.turnChords", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.turnChords", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.turnChords", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.turnChords", { notAParam: 1 }, -32602)));
});

describe("markers.sketchSong", () => {
  test("example: A loop becomes six sections", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}},{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4}},{"method":"markers.add","params":{"seconds":0,"name":"Loop"}}], (s) => expectResult(s, "markers.sketchSong", {"id":"m1"}, {"markers":[{"id":"m1","seconds":0,"name":"Intro","colour":0,"end":null},{"id":"m6","seconds":2,"name":"Verse","colour":1,"end":null},{"id":"m5","seconds":4,"name":"Chorus","colour":2,"end":null},{"id":"m4","seconds":6,"name":"Breakdown","colour":3,"end":null},{"id":"m3","seconds":8,"name":"Chorus","colour":2,"end":null},{"id":"m2","seconds":10,"name":"Outro","colour":0,"end":null}]}, ["/markers"])));
  test("emits markers.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}},{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4}},{"method":"markers.add","params":{"seconds":0,"name":"Loop"}}], (s) => expectEvent(s, "markers.sketchSong", {"id":"m1"}, "markers.changed")));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":4}},{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":4}},{"method":"markers.add","params":{"seconds":0,"name":"Loop"}}], (s) => expectEvent(s, "markers.sketchSong", {"id":"m1"}, "clips.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "markers.sketchSong", {"id":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "markers.sketchSong", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.sketchSong", { notAParam: 1 }, -32602)));
});

describe("markers.arrangeByName", () => {
  test("example: The bass waits for the chorus", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":0,"name":"Intro"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.arrangeByName", {}, {"clips":1,"sections":[{"marker":"m1","name":"Intro","out":["drums"]}]}, ["/clips","/sections/0/name","/sections/0/out/0"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"midi","name":"Keys","clock":"a"}},{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":36,"velocity":0.8}]}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":0,"name":"Intro"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.arrangeByName", {}, "clips.changed")));
  test("example: A song without sections is refused", () => withServer([], (s) => expectError(s, "markers.arrangeByName", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.arrangeByName", { notAParam: 1 }, -32602)));
});

describe("markers.dynamicsByName", () => {
  test("example: The verse comes down under the chorus", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":8,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.dynamicsByName", {}, {"notes":1,"sections":[{"gain":0.82,"marker":"m1","name":"Verse"}]}, ["/notes","/sections/0/name","/sections/0/marker"])));
  test("emits clips.changed", () => withServer([{"method":"clips.addMidi","params":{"track":"drums","start":0,"length":16,"notes":[{"start":0,"length":1,"pitch":60,"velocity":0.8},{"start":8,"length":1,"pitch":64,"velocity":0.8}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.dynamicsByName", {}, "clips.changed")));
  test("example: A song without sections is refused", () => withServer([], (s) => expectError(s, "markers.dynamicsByName", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.dynamicsByName", { notAParam: 1 }, -32602)));
});

describe("markers.varyByName", () => {
  test("example: The verse's drums come down to the kick and snare", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36},{"start":0.5,"length":0.25,"pitch":42},{"start":1,"length":0.25,"pitch":38},{"start":1.5,"length":0.25,"pitch":42}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectResult(s, "markers.varyByName", {}, {"sections":[{"change":"simpleDrums","marker":"m1","name":"Verse"}]}, ["/sections/0/name","/sections/0/change"])));
  test("emits clips.changed", () => withServer([{"method":"tracks.add","params":{"kind":"trigger","name":"Kit","clock":"a"}},{"method":"clips.addMidi","params":{"track":"t3","start":0,"length":16,"notes":[{"start":0,"length":0.25,"pitch":36},{"start":0.5,"length":0.25,"pitch":42},{"start":1,"length":0.25,"pitch":38},{"start":1.5,"length":0.25,"pitch":42}]}},{"method":"markers.add","params":{"seconds":0,"name":"Verse"}},{"method":"markers.add","params":{"seconds":4,"name":"Chorus"}}], (s) => expectEvent(s, "markers.varyByName", {}, "clips.changed")));
  test("example: A song without a verse or a chorus is refused", () => withServer([], (s) => expectError(s, "markers.varyByName", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "markers.varyByName", { notAParam: 1 }, -32602)));
});

describe("mixer.controls", () => {
  test("example: A synth track's controls", () => withServer([], (s) => expectResult(s, "mixer.controls", {"strip":"bells"}, {"strip":"bells","controls":[{"id":"gain","label":"Volume","kind":"fader","unit":"dB","min":0,"max":4,"default":0.8,"target":"gain","main":true,"value":0.8,"automated":false,"source":"built-in","learned":"","mid":1},{"id":"pan","label":"Pan","kind":"knob","unit":"","min":-1,"max":1,"default":0,"target":"pan","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"mute","label":"Mute","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"mute","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"solo","label":"Solo","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"solo","main":false,"value":0,"automated":false,"source":"built-in","learned":""}]}, ["/controls/0/id","/controls/0/unit","/controls/0/main","/controls/3/id"])));
  test("over OSC: A synth track's controls", () => withServer([], (s) => expectOscAccepted(s, "mixer.controls", ["bells"])));
  test("example: An unknown strip is not found", () => withServer([], (s) => expectError(s, "mixer.controls", {"strip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.controls", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.controls", { notAParam: 1 }, -32602)));
});

describe("mixer.setControl", () => {
  test("example: Pull the bells down to half", () => withServer([], (s) => expectResult(s, "mixer.setControl", {"strip":"bells","control":"gain","value":0.5}, {"strip":"bells","controls":[{"id":"gain","label":"Volume","kind":"fader","unit":"dB","min":0,"max":4,"default":0.8,"target":"gain","main":true,"value":0.5,"automated":false,"source":"built-in","learned":"","mid":1},{"id":"pan","label":"Pan","kind":"knob","unit":"","min":-1,"max":1,"default":0,"target":"pan","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"mute","label":"Mute","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"mute","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"solo","label":"Solo","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"solo","main":false,"value":0,"automated":false,"source":"built-in","learned":""}]}, ["/controls/0/value"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setControl", {"strip":"bells","control":"gain","value":0.5}, "mixer.changed")));
  test("over OSC: Pull the bells down to half", () => withServer([], (s) => expectOscAccepted(s, "mixer.setControl", ["bells","gain",0.5])));
  test("example: An unknown control is not found", () => withServer([], (s) => expectError(s, "mixer.setControl", {"strip":"bells","control":"wobble","value":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setControl", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setControl", { notAParam: 1 }, -32602)));
});

describe("mixer.pinControl", () => {
  test("example: Put the synth's tone on the strip", () => withServer([], (s) => expectResult(s, "mixer.pinControl", {"strip":"bells","control":{"target":"param:0:tone"}}, {"strip":"bells","controls":[{"id":"gain","label":"Volume","kind":"fader","unit":"dB","min":0,"max":4,"default":0.8,"target":"gain","main":true,"value":0.8,"automated":false,"source":"built-in","learned":"","mid":1},{"id":"pan","label":"Pan","kind":"knob","unit":"","min":-1,"max":1,"default":0,"target":"pan","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"mute","label":"Mute","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"mute","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"solo","label":"Solo","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"solo","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"param:0:tone","label":"Tone","kind":"knob","unit":"","min":0,"max":1,"default":0.25,"target":"param:0:tone","main":false,"value":0.25,"automated":false,"source":"pinned","learned":""}]}, ["/controls/4/id","/controls/4/label","/controls/4/source"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.pinControl", {"strip":"bells","control":{"target":"param:0:tone"}}, "mixer.changed")));
  test("example: A parameter that isn't there", () => withServer([], (s) => expectError(s, "mixer.pinControl", {"strip":"bells","control":{"target":"param:0:nope"}}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.pinControl", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.pinControl", { notAParam: 1 }, -32602)));
});

describe("mixer.unpinControl", () => {
  test("example: Take the tone knob off again", () => withServer([{"method":"mixer.pinControl","params":{"strip":"bells","control":{"target":"param:0:tone"}}}], (s) => expectResult(s, "mixer.unpinControl", {"strip":"bells","control":"param:0:tone"}, {"strip":"bells","controls":[{"id":"gain","label":"Volume","kind":"fader","unit":"dB","min":0,"max":4,"default":0.8,"target":"gain","main":true,"value":0.8,"automated":false,"source":"built-in","learned":"","mid":1},{"id":"pan","label":"Pan","kind":"knob","unit":"","min":-1,"max":1,"default":0,"target":"pan","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"mute","label":"Mute","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"mute","main":false,"value":0,"automated":false,"source":"built-in","learned":""},{"id":"solo","label":"Solo","kind":"toggle","unit":"","min":0,"max":1,"default":0,"target":"solo","main":false,"value":0,"automated":false,"source":"built-in","learned":""}]}, ["/controls/3/id"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.pinControl","params":{"strip":"bells","control":{"target":"param:0:tone"}}}], (s) => expectEvent(s, "mixer.unpinControl", {"strip":"bells","control":"param:0:tone"}, "mixer.changed")));
  test("over OSC: Take the tone knob off again", () => withServer([{"method":"mixer.pinControl","params":{"strip":"bells","control":{"target":"param:0:tone"}}}], (s) => expectOscAccepted(s, "mixer.unpinControl", ["bells","param:0:tone"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.unpinControl", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.unpinControl", { notAParam: 1 }, -32602)));
});

describe("mixer.declareControls", () => {
  test("example: A light: intensity in percent", () => withServer([], (s) => expectResult(s, "mixer.declareControls", {"strip":"bells","controls":[{"id":"intensity","label":"Intensity","kind":"fader","unit":"%","min":0,"max":100,"target":"port:dmx:1"}]}, {"strip":"bells","controls":[{"id":"intensity","label":"Intensity","kind":"fader","unit":"%","min":0,"max":100,"default":0,"target":"port:dmx:1","main":true,"value":0,"automated":false,"source":"declared","learned":""}]}, ["/controls/0/id","/controls/0/unit","/controls/0/main","/controls/0/source"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.declareControls", {"strip":"bells","controls":[{"id":"intensity","label":"Intensity","kind":"fader","unit":"%","min":0,"max":100,"target":"port:dmx:1"}]}, "mixer.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.declareControls", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.declareControls", { notAParam: 1 }, -32602)));
});

describe("mixer.groups", () => {
  test("example: A new project's Main group", () => withServer([], (s) => expectResult(s, "mixer.groups", {}, {"groups":[{"id":"main","name":"Main","kind":"sum","link":false,"members":["drums","bells"],"output":"out:1-2","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}]}, ["/groups/0/id","/groups/0/output","/groups/0/members"])));
  test("over OSC: A new project's Main group", () => withServer([], (s) => expectOscAccepted(s, "mixer.groups", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.groups", { notAParam: 1 }, -32602)));
});

describe("mixer.addGroup", () => {
  test("example: A drum group", () => withServer([], (s) => expectResult(s, "mixer.addGroup", {"name":"Drums","members":["drums","bells"]}, {"id":"g1","name":"Drums","kind":"sum","link":false,"members":["drums","bells"],"output":"main","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}, ["/id","/kind","/members/1","/output"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.addGroup", {"name":"Drums","members":["drums","bells"]}, "mixer.changed")));
  test("example: A VCA for the band", () => withServer([], (s) => expectResult(s, "mixer.addGroup", {"name":"Band","kind":"vca","members":["drums"]}, {"id":"g1","name":"Band","kind":"vca","link":false,"members":["drums"],"output":"main","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}, ["/kind","/output"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.addGroup", {"name":"Band","kind":"vca","members":["drums"]}, "mixer.changed")));
  test("example: Members must exist", () => withServer([], (s) => expectError(s, "mixer.addGroup", {"members":["nope"]}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.addGroup", { notAParam: 1 }, -32602)));
});

describe("mixer.updateGroup", () => {
  test("example: Pull a group down", () => withServer([{"method":"mixer.addGroup","params":{"members":["drums"]}}], (s) => expectResult(s, "mixer.updateGroup", {"group":"g1","gain":0.5}, {"id":"g1","name":"Group 1","kind":"sum","link":false,"members":["drums"],"output":"main","port":"","gain":0.5,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}, ["/gain","/members/0"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addGroup","params":{"members":["drums"]}}], (s) => expectEvent(s, "mixer.updateGroup", {"group":"g1","gain":0.5}, "mixer.changed")));
  test("example: An unknown group", () => withServer([], (s) => expectError(s, "mixer.updateGroup", {"group":"g9"}, 1001)));
  test("example: A group cannot go into itself", () => withServer([], (s) => expectError(s, "mixer.updateGroup", {"group":"main","output":"main"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.updateGroup", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.updateGroup", { notAParam: 1 }, -32602)));
});

describe("mixer.duplicateGroup", () => {
  test("example: A second drum group", () => withServer([{"method":"mixer.addGroup","params":{"name":"Drums","members":["drums"]}}], (s) => expectResult(s, "mixer.duplicateGroup", {"group":"g1"}, {"id":"g2","name":"Drums 2","kind":"sum","link":false,"members":["t3"],"output":"main","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}, ["/id","/name","/kind","/output"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addGroup","params":{"name":"Drums","members":["drums"]}}], (s) => expectEvent(s, "mixer.duplicateGroup", {"group":"g1"}, "mixer.changed")));
  test("over OSC: A second drum group", () => withServer([{"method":"mixer.addGroup","params":{"name":"Drums","members":["drums"]}}], (s) => expectOscAccepted(s, "mixer.duplicateGroup", ["g1"])));
  test("example: An unknown group is not found", () => withServer([], (s) => expectError(s, "mixer.duplicateGroup", {"group":"g9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.duplicateGroup", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.duplicateGroup", { notAParam: 1 }, -32602)));
});

describe("mixer.removeGroup", () => {
  test("example: Remove a group", () => withServer([{"method":"mixer.addGroup","params":{}}], (s) => expectResult(s, "mixer.removeGroup", {"group":"g1"}, {"removed":true}, ["/removed"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addGroup","params":{}}], (s) => expectEvent(s, "mixer.removeGroup", {"group":"g1"}, "mixer.changed")));
  test("over OSC: Remove a group", () => withServer([{"method":"mixer.addGroup","params":{}}], (s) => expectOscAccepted(s, "mixer.removeGroup", ["g1"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.removeGroup", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.removeGroup", { notAParam: 1 }, -32602)));
});

describe("mixer.learn", () => {
  test("example: Learn the bells' fader", () => withServer([], (s) => expectResult(s, "mixer.learn", {"strip":"bells","control":"gain"}, {"learning":true,"strip":"bells","control":"gain"}, ["/learning","/control"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.learn", {"strip":"bells","control":"gain"}, "mixer.changed")));
  test("over OSC: Learn the bells' fader", () => withServer([], (s) => expectOscAccepted(s, "mixer.learn", ["bells","gain"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.learn", { notAParam: 1 }, -32602)));
});

describe("mixer.oscControl", () => {
  test("example: A fader nothing has learned yet", () => withServer([], (s) => expectResult(s, "mixer.oscControl", {"address":"/1/fader1","value":0.5}, {"address":"/1/fader1","learned":false,"moved":false}, [])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.oscControl", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.oscControl", { notAParam: 1 }, -32602)));
});

describe("mixer.unlearn", () => {
  test("example: Nothing learned", () => withServer([], (s) => expectError(s, "mixer.unlearn", {"strip":"bells","control":"gain"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.unlearn", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.unlearn", { notAParam: 1 }, -32602)));
});

describe("mixer.meters", () => {
  test("example: Meters before playing", () => withServer([], (s) => expectResult(s, "mixer.meters", {}, {"strips":[{"strip":"drums","peak":[-144,-144],"rms":[-144,-144],"clipped":false}],"loudness":{"momentary":-144,"shortTerm":-144,"integrated":-144,"maxMomentary":-144,"maxShortTerm":-144,"range":0,"maxPeak":-144,"truePeak":-144,"maxTruePeak":-144,"correlation":0,"width":0,"balance":0}}, ["/strips/0/strip","/strips/0/clipped","/loudness/integrated"])));
  test("over OSC: Meters before playing", () => withServer([], (s) => expectOscAccepted(s, "mixer.meters", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.meters", { notAParam: 1 }, -32602)));
});

describe("mixer.resetMeters", () => {
  test("example: Start measuring again", () => withServer([], (s) => expectResult(s, "mixer.resetMeters", {}, {"reset":true}, ["/reset"])));
  test("over OSC: Start measuring again", () => withServer([], (s) => expectOscAccepted(s, "mixer.resetMeters", [])));
  test("example: No such group", () => withServer([], (s) => expectError(s, "mixer.resetMeters", {"strip":"nope"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.resetMeters", { notAParam: 1 }, -32602)));
});

describe("mixer.loudness", () => {
  test("example: The main group before playing", () => withServer([], (s) => expectResult(s, "mixer.loudness", {"strip":"main"}, {"strip":"main","loudness":{"momentary":-144,"shortTerm":-144,"integrated":-144,"maxMomentary":-144,"maxShortTerm":-144,"range":0,"maxPeak":-144,"truePeak":-144,"maxTruePeak":-144,"correlation":0,"width":0,"balance":0}}, ["/strip","/loudness/integrated","/loudness/range"])));
  test("over OSC: The main group before playing", () => withServer([], (s) => expectOscAccepted(s, "mixer.loudness", ["main"])));
  test("example: A track has no loudness meter", () => withServer([], (s) => expectError(s, "mixer.loudness", {"strip":"drums"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.loudness", { notAParam: 1 }, -32602)));
});

describe("mixer.spectrum", () => {
  test("example: Eight bands of the main group before playing", () => withServer([], (s) => expectResult(s, "mixer.spectrum", {"strip":"main","bands":8}, {"strip":"main","sampleRate":48000,"frequencies":[30.8,73,173.2,410.7,973.9,2309.6,5476.8,12987.6],"levels":[-120,-120,-120,-120,-120,-120,-120,-120]}, ["/strip","/levels","/frequencies/0","/frequencies/7"])));
  test("example: A strip that is not there has no spectrum", () => withServer([], (s) => expectError(s, "mixer.spectrum", {"strip":"nope"}, 1001)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.spectrum", { notAParam: 1 }, -32602)));
});

describe("mixer.setSlotBypass", () => {
  test("example: Bypass the bells' instrument", () => withServer([], (s) => expectResult(s, "mixer.setSlotBypass", {"strip":"bells","slot":0,"bypass":true}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[true,false,false,false,false],"slotMix":[1,1,1,1,1]}, ["/slotBypass/0"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setSlotBypass", {"strip":"bells","slot":0,"bypass":true}, "mixer.changed")));
  test("over OSC: Bypass the bells' instrument", () => withServer([], (s) => expectOscAccepted(s, "mixer.setSlotBypass", ["bells",0,true])));
  test("example: A slot that isn't there", () => withServer([], (s) => expectError(s, "mixer.setSlotBypass", {"strip":"master","slot":4,"bypass":true}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotBypass", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotBypass", { notAParam: 1 }, -32602)));
});

describe("mixer.setSlotMix", () => {
  test("example: Half wet on the first insert", () => withServer([], (s) => expectResult(s, "mixer.setSlotMix", {"strip":"bells","slot":1,"mix":0.5}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,false,false,false,false],"slotMix":[1,0.5,1,1,1]}, ["/slotMix/1"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setSlotMix", {"strip":"bells","slot":1,"mix":0.5}, "mixer.changed")));
  test("over OSC: Half wet on the first insert", () => withServer([], (s) => expectOscAccepted(s, "mixer.setSlotMix", ["bells",1,0.5])));
  test("example: An unknown strip is not found", () => withServer([], (s) => expectError(s, "mixer.setSlotMix", {"strip":"nope","slot":1,"mix":0.5}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotMix", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotMix", { notAParam: 1 }, -32602)));
});

describe("mixer.setSlotSidechain", () => {
  test("example: The bells' first insert listens to the drums", () => withServer([], (s) => expectResult(s, "mixer.setSlotSidechain", {"strip":"bells","slot":1,"source":"drums"}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,false,false,false,false],"slotMix":[1,1,1,1,1],"slotSidechain":["","drums","","",""],"slotTakesSidechain":[false,false,false,false,false]}, ["/slotSidechain/1"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setSlotSidechain", {"strip":"bells","slot":1,"source":"drums"}, "mixer.changed")));
  test("over OSC: The bells' first insert listens to the drums", () => withServer([], (s) => expectOscAccepted(s, "mixer.setSlotSidechain", ["bells",1,"drums"])));
  test("example: An unknown strip is not found", () => withServer([], (s) => expectError(s, "mixer.setSlotSidechain", {"strip":"nope","slot":1,"source":"drums"}, 1001)));
  test("example: A track cannot listen to itself", () => withServer([], (s) => expectError(s, "mixer.setSlotSidechain", {"strip":"bells","slot":1,"source":"bells"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotSidechain", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setSlotSidechain", { notAParam: 1 }, -32602)));
});

describe("mixer.moveSlot", () => {
  test("example: Move the first insert to the end", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":1,"bypass":true}}], (s) => expectResult(s, "mixer.moveSlot", {"strip":"bells","from":1,"to":4}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,false,false,false,true],"slotMix":[1,1,1,1,1]}, ["/slotBypass/1","/slotBypass/4"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":1,"bypass":true}}], (s) => expectEvent(s, "mixer.moveSlot", {"strip":"bells","from":1,"to":4}, "mixer.changed")));
  test("over OSC: Move the first insert to the end", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":1,"bypass":true}}], (s) => expectOscAccepted(s, "mixer.moveSlot", ["bells",1,4])));
  test("example: The instrument stays first", () => withServer([], (s) => expectError(s, "mixer.moveSlot", {"strip":"bells","from":0,"to":2}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.moveSlot", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.moveSlot", { notAParam: 1 }, -32602)));
});

describe("mixer.removeSlot", () => {
  test("example: Remove the first insert", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":2,"bypass":true}}], (s) => expectResult(s, "mixer.removeSlot", {"strip":"bells","slot":1}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"slotBypass":[false,true,false,false,false],"slotMix":[1,1,1,1,1]}, ["/slotBypass/1","/slotBypass/2"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":2,"bypass":true}}], (s) => expectEvent(s, "mixer.removeSlot", {"strip":"bells","slot":1}, "mixer.changed")));
  test("over OSC: Remove the first insert", () => withServer([{"method":"mixer.setSlotBypass","params":{"strip":"bells","slot":2,"bypass":true}}], (s) => expectOscAccepted(s, "mixer.removeSlot", ["bells",1])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.removeSlot", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.removeSlot", { notAParam: 1 }, -32602)));
});

describe("mixer.modulatorTypes", () => {
  test("example: The types", () => withServer([], (s) => expectResult(s, "mixer.modulatorTypes", {}, {"types":[{"type":"lfo","name":"LFO","settings":[{"id":"on","name":"On","min":0,"max":1,"default":1}]}]}, ["/types/0/type","/types/0/name","/types/0/settings/0"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.modulatorTypes", { notAParam: 1 }, -32602)));
});

describe("mixer.modulators", () => {
  test("example: A track with none", () => withServer([], (s) => expectResult(s, "mixer.modulators", {"strip":"bells"}, {"strip":"bells","modulators":[]}, [])));
  test("over OSC: A track with none", () => withServer([], (s) => expectOscAccepted(s, "mixer.modulators", ["bells"])));
  test("example: An unknown strip is not found", () => withServer([], (s) => expectError(s, "mixer.modulators", {"strip":"nope"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.modulators", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.modulators", { notAParam: 1 }, -32602)));
});

describe("mixer.setModulators", () => {
  test("example: A slow LFO on the pan and an envelope on the gain", () => withServer([], (s) => expectResult(s, "mixer.setModulators", {"strip":"bells","modulators":[{"type":"lfo","settings":{"sync":0,"rate":0.5},"routes":[{"target":"pan","amount":0.6}]},{"type":"envelope","routes":[{"target":"gain","amount":0.5}]}]}, {"strip":"bells","modulators":[{"id":"m1","type":"lfo","settings":{"rate":0.5,"sync":0},"routes":[{"target":"pan","amount":0.6}],"now":0},{"id":"m2","type":"envelope","settings":{},"routes":[{"target":"gain","amount":0.5}],"now":0}]}, ["/modulators/0/id","/modulators/0/type","/modulators/0/settings","/modulators/0/routes","/modulators/1/id","/modulators/1/routes"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setModulators", {"strip":"bells","modulators":[{"type":"lfo","settings":{"sync":0,"rate":0.5},"routes":[{"target":"pan","amount":0.6}]},{"type":"envelope","routes":[{"target":"gain","amount":0.5}]}]}, "mixer.changed")));
  test("example: A follower needs a strip that exists", () => withServer([], (s) => expectError(s, "mixer.setModulators", {"strip":"bells","modulators":[{"type":"follower","source":"nobody"}]}, 1004)));
  test("example: An unknown strip is not found", () => withServer([], (s) => expectError(s, "mixer.setModulators", {"strip":"nope","modulators":[]}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setModulators", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setModulators", { notAParam: 1 }, -32602)));
});

describe("mixer.addModulator", () => {
  test("example: An LFO on the bells", () => withServer([], (s) => expectResult(s, "mixer.addModulator", {"strip":"bells","type":"lfo"}, {"strip":"bells","id":"m1","modulators":[{"id":"m1","type":"lfo","settings":{},"routes":[],"now":0}]}, ["/id","/modulators/0/id","/modulators/0/type"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.addModulator", {"strip":"bells","type":"lfo"}, "mixer.changed")));
  test("over OSC: An LFO on the bells", () => withServer([], (s) => expectOscAccepted(s, "mixer.addModulator", ["bells","lfo"])));
  test("example: A follower that listens to the drums", () => withServer([], (s) => expectResult(s, "mixer.addModulator", {"strip":"bells","type":"follower","source":"drums"}, {"strip":"bells","id":"m1","modulators":[{"id":"m1","type":"follower","settings":{},"source":"drums","routes":[],"now":0}]}, ["/modulators/0/source"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.addModulator", {"strip":"bells","type":"follower","source":"drums"}, "mixer.changed")));
  test("example: An unknown type is refused", () => withServer([], (s) => expectError(s, "mixer.addModulator", {"strip":"bells","type":"wobble"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.addModulator", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.addModulator", { notAParam: 1 }, -32602)));
});

describe("mixer.removeModulator", () => {
  test("example: Remove the LFO", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectResult(s, "mixer.removeModulator", {"strip":"bells","id":"m1"}, {"strip":"bells","modulators":[]}, [])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectEvent(s, "mixer.removeModulator", {"strip":"bells","id":"m1"}, "mixer.changed")));
  test("over OSC: Remove the LFO", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectOscAccepted(s, "mixer.removeModulator", ["bells","m1"])));
  test("example: An unknown modulator is refused", () => withServer([], (s) => expectError(s, "mixer.removeModulator", {"strip":"bells","id":"m7"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.removeModulator", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.removeModulator", { notAParam: 1 }, -32602)));
});

describe("mixer.setModulatorSetting", () => {
  test("example: Two cycles a second", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectResult(s, "mixer.setModulatorSetting", {"strip":"bells","id":"m1","setting":"rate","value":2}, {"strip":"bells","modulators":[{"id":"m1","type":"lfo","settings":{"rate":2},"routes":[],"now":0}]}, ["/modulators/0/settings"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectEvent(s, "mixer.setModulatorSetting", {"strip":"bells","id":"m1","setting":"rate","value":2}, "mixer.changed")));
  test("over OSC: Two cycles a second", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectOscAccepted(s, "mixer.setModulatorSetting", ["bells","m1","rate",2])));
  test("example: A setting the type does not have is refused", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectError(s, "mixer.setModulatorSetting", {"strip":"bells","id":"m1","setting":"attack","value":5}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setModulatorSetting", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setModulatorSetting", { notAParam: 1 }, -32602)));
});

describe("mixer.routeModulator", () => {
  test("example: The LFO moves the pan", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectResult(s, "mixer.routeModulator", {"strip":"bells","id":"m1","target":"pan","amount":0.5}, {"strip":"bells","modulators":[{"id":"m1","type":"lfo","settings":{},"routes":[{"target":"pan","amount":0.5}],"now":0}]}, ["/modulators/0/routes"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectEvent(s, "mixer.routeModulator", {"strip":"bells","id":"m1","target":"pan","amount":0.5}, "mixer.changed")));
  test("over OSC: The LFO moves the pan", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectOscAccepted(s, "mixer.routeModulator", ["bells","m1","pan",0.5])));
  test("example: Mute cannot be modulated", () => withServer([{"method":"mixer.addModulator","params":{"strip":"bells","type":"lfo"}}], (s) => expectError(s, "mixer.routeModulator", {"strip":"bells","id":"m1","target":"mute","amount":0.5}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.routeModulator", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.routeModulator", { notAParam: 1 }, -32602)));
});

describe("kinds.list", () => {
  test("example: The bundled kinds", () => withServer([], (s) => expectResult(s, "kinds.list", {}, {"kinds":[{"id":"audio","name":"Audio","description":"Records and plays audio clips. Listens to the first audio input.","holds":["audio"],"inputs":{"audio":true,"midi":false},"monitor":"auto","gain":0.8,"player":"stretch","slots":[],"signal":null,"editor":"audio","lane":"waveform","colour":"","controls":[],"owner":"bundled","folder":"","enabled":true,"replaces":false}]}, ["/kinds/0/id","/kinds/0/holds","/kinds/0/owner"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.list", { notAParam: 1 }, -32602)));
});

describe("kinds.get", () => {
  test("example: The audio kind", () => withServer([], (s) => expectResult(s, "kinds.get", {"kind":"audio"}, {"id":"audio","name":"Audio","description":"Records and plays audio clips. Listens to the first audio input.","holds":["audio"],"inputs":{"audio":true,"midi":false},"monitor":"auto","gain":0.8,"player":"stretch","slots":[],"signal":null,"editor":"audio","lane":"waveform","colour":"","controls":[],"owner":"bundled","folder":"","enabled":true,"replaces":false}, ["/editor","/inputs","/enabled"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "kinds.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.get", { notAParam: 1 }, -32602)));
});

describe("kinds.register", () => {
  test("example: Offer a motor axis track", () => withServer([], (s) => expectResult(s, "kinds.register", {"kind":{"id":"org.example.axis","name":"Motor axis","holds":["signal"],"signal":{"type":"","port":"","loop":0,"lanes":[{"id":"position","name":"Position","max":1,"address":"/axis/position"}]},"colour":"#0d9488"}}, {"colour":"#0d9488","controls":[],"description":"","editor":"","enabled":true,"folder":"","gain":0.8,"holds":["signal"],"id":"org.example.axis","inputs":{"audio":false,"midi":false},"lane":"","midiEffects":false,"monitor":"auto","name":"Motor axis","owner":"client","player":"stretch","replaces":false,"signal":{"lanes":[{"address":"/axis/position","cues":[],"default":0,"id":"position","kind":"curve","max":1,"min":0,"name":"Position","points":[]}],"loop":0,"port":"","type":""},"slots":[]}, ["/id","/holds","/colour","/owner","/signal/lanes/0/id"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "kinds.register", {"kind":{"id":"org.example.axis","name":"Motor axis","holds":["signal"],"signal":{"type":"","port":"","loop":0,"lanes":[{"id":"position","name":"Position","max":1,"address":"/axis/position"}]},"colour":"#0d9488"}}, "tracks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "kinds.register", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.register", { notAParam: 1 }, -32602)));
});

describe("kinds.unregister", () => {
  test("example: Take back the motor axis kind", () => withServer([{"method":"kinds.register","params":{"kind":{"id":"org.example.axis","holds":["signal"],"signal":{"type":"","port":"","loop":0,"lanes":[{"id":"position"}]}}}}], (s) => expectResult(s, "kinds.unregister", {"kind":"org.example.axis"}, {"removed":"org.example.axis"}, ["/removed"])));
  test("emits tracks.changed", () => withServer([{"method":"kinds.register","params":{"kind":{"id":"org.example.axis","holds":["signal"],"signal":{"type":"","port":"","loop":0,"lanes":[{"id":"position"}]}}}}], (s) => expectEvent(s, "kinds.unregister", {"kind":"org.example.axis"}, "tracks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "kinds.unregister", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.unregister", { notAParam: 1 }, -32602)));
});

describe("kinds.setEnabled", () => {
  test("example: Turn off signal tracks", () => withServer([], (s) => expectResult(s, "kinds.setEnabled", {"kind":"signal","enabled":false}, {"id":"signal","name":"Audio","description":"Records and plays audio clips. Listens to the first audio input.","holds":["audio"],"inputs":{"audio":true,"midi":false},"monitor":"auto","gain":0.8,"player":"stretch","slots":[],"signal":null,"editor":"audio","lane":"waveform","colour":"","controls":[],"owner":"bundled","folder":"","enabled":false,"replaces":false}, ["/id","/enabled"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "kinds.setEnabled", {"kind":"signal","enabled":false}, "tracks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "kinds.setEnabled", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.setEnabled", { notAParam: 1 }, -32602)));
});

describe("kinds.reload", () => {
  test("example: Nothing in the folder yet", () => withServer([], (s) => expectResult(s, "kinds.reload", {}, {"folder":"{tmp}/kinds","kinds":[{"id":"audio","name":"Audio","description":"Records and plays audio clips. Listens to the first audio input.","holds":["audio"],"inputs":{"audio":true,"midi":false},"monitor":"auto","gain":0.8,"player":"stretch","slots":[],"signal":null,"editor":"audio","lane":"waveform","colour":"","controls":[],"owner":"bundled","folder":"","enabled":true,"replaces":false}],"errors":[]}, ["/folder","/errors","/kinds/0/id"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "kinds.reload", {}, "tracks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "kinds.reload", { notAParam: 1 }, -32602)));
});

describe("library.list", () => {
  test("example: The track kinds", () => withServer([], (s) => expectResult(s, "library.list", {"type":"kind"}, {"items":[{"id":"kind:audio","type":"kind","name":"Audio","description":"Records and plays audio clips. Listens to the first audio input.","version":"","source":"built-in","from":"","fromName":"","path":"","enabled":true,"active":false,"status":"on","problem":"","inUse":0,"can":{"toggle":true,"reload":false,"reveal":false,"remove":false,"use":false},"adds":[{"type":"track kind","name":"Audio track","detail":"holds audio clips"}],"permissions":[],"hardware":[]}],"folders":{"kinds":"{tmp}/kinds","modules":"{tmp}/modules","themes":"{tmp}/themes","layouts":"{tmp}/layouts"}}, ["/items/0/id","/items/0/type","/items/0/source","/items/0/can"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "library.list", { notAParam: 1 }, -32602)));
});

describe("library.setEnabled", () => {
  test("example: Turn off the signal track kind", () => withServer([], (s) => expectResult(s, "library.setEnabled", {"item":"kind:signal","enabled":false}, {"item":{"id":"kind:signal","type":"kind","name":"Signal","description":"Records and plays audio clips. Listens to the first audio input.","version":"","source":"built-in","from":"","fromName":"","path":"","enabled":false,"active":false,"status":"off","problem":"","inUse":0,"can":{"toggle":true,"reload":false,"reveal":false,"remove":false,"use":false},"adds":[{"type":"track kind","name":"Audio track","detail":"holds audio clips"}],"permissions":[],"hardware":[]}}, ["/item/id","/item/enabled","/item/status"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "library.setEnabled", {"item":"kind:signal","enabled":false}, "tracks.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "library.setEnabled", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "library.setEnabled", { notAParam: 1 }, -32602)));
});

describe("library.reload", () => {
  test("example: Read every folder again", () => withServer([], (s) => expectResult(s, "library.reload", {}, {"item":null,"errors":[]}, ["/item","/errors"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "library.reload", {}, "tracks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "library.reload", { notAParam: 1 }, -32602)));
});

describe("library.remove", () => {
  test("example: Built-ins stay", () => withServer([], (s) => expectError(s, "library.remove", {"item":"kind:audio"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "library.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "library.remove", { notAParam: 1 }, -32602)));
});

describe("performance.get", () => {
  test("example: Read the load", () => withServer([], (s) => expectResult(s, "performance.get", {}, {"sampleRate":48000,"blockSize":256,"load":0,"peakLoad":0,"blocks":0,"lateBlocks":0,"dropouts":-1,"tracks":[{"track":"bells","load":0,"peakLoad":0}]}, ["/dropouts"])));
  test("over OSC: Read the load", () => withServer([], (s) => expectOscAccepted(s, "performance.get", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "performance.get", { notAParam: 1 }, -32602)));
});

describe("performance.reset", () => {
  test("example: Start counting again", () => withServer([], (s) => expectResult(s, "performance.reset", {}, {"sampleRate":48000,"blockSize":256,"load":0,"peakLoad":0,"blocks":0,"lateBlocks":0,"dropouts":-1,"tracks":[{"track":"bells","load":0,"peakLoad":0}]}, ["/dropouts"])));
  test("over OSC: Start counting again", () => withServer([], (s) => expectOscAccepted(s, "performance.reset", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "performance.reset", { notAParam: 1 }, -32602)));
});

describe("samples.roots", () => {
  test("example: A new library", () => withServer([], (s) => expectResult(s, "samples.roots", {}, {"roots":[],"scan":{"scanning":false,"folder":"","seen":0,"analysed":0,"samples":0}}, ["/roots"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.roots", { notAParam: 1 }, -32602)));
});

describe("samples.addRoot", () => {
  test("example: Add a folder", () => withServer([], (s) => expectResult(s, "samples.addRoot", {"path":"{repo}/tests/references"}, {"roots":[{"path":"{repo}/tests/references","name":"references","samples":0,"exists":true}],"scan":{"scanning":false,"folder":"","seen":0,"analysed":0,"samples":0}}, ["/roots/0/name","/roots/0/exists"])));
  test("emits samples.changed", () => withServer([], (s) => expectEvent(s, "samples.addRoot", {"path":"{repo}/tests/references"}, "samples.changed")));
  test("example: Not a folder", () => withServer([], (s) => expectError(s, "samples.addRoot", {"path":"{tmp}/nothing-here"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.addRoot", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.addRoot", { notAParam: 1 }, -32602)));
});

describe("samples.removeRoot", () => {
  test("example: Not in the library", () => withServer([], (s) => expectError(s, "samples.removeRoot", {"path":"{tmp}"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.removeRoot", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.removeRoot", { notAParam: 1 }, -32602)));
});

describe("samples.scan", () => {
  test("example: Nothing to scan", () => withServer([], (s) => expectResult(s, "samples.scan", {}, {"scanning":false,"folder":"","seen":0,"analysed":0,"samples":0}, ["/samples"])));
  test("emits samples.changed", () => withServer([], (s) => expectEvent(s, "samples.scan", {}, "samples.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.scan", { notAParam: 1 }, -32602)));
});

describe("samples.sources", () => {
  test("example: What is known", () => withServer([], (s) => expectResult(s, "samples.sources", {}, {"sources":[{"id":"splice","name":"Splice","path":"/Users/me/Splice/sounds","exists":true,"added":false}]}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.sources", { notAParam: 1 }, -32602)));
});

describe("samples.addRemote", () => {
  test("example: One kick that is still in the store", () => withServer([], (s) => expectResult(s, "samples.addRemote", {"samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}],"provider":"org.example.store"}, {"listed":1}, ["/listed"])));
  test("emits samples.changed", () => withServer([], (s) => expectEvent(s, "samples.addRemote", {"samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}],"provider":"org.example.store"}, "samples.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.addRemote", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.addRemote", { notAParam: 1 }, -32602)));
});

describe("samples.removeRemote", () => {
  test("example: Forget everything from one store", () => withServer([{"method":"samples.addRemote","params":{"provider":"org.example.store","samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]}}], (s) => expectResult(s, "samples.removeRemote", {"provider":"org.example.store"}, {"removed":1}, ["/removed"])));
  test("emits samples.changed", () => withServer([{"method":"samples.addRemote","params":{"provider":"org.example.store","samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]}}], (s) => expectEvent(s, "samples.removeRemote", {"provider":"org.example.store"}, "samples.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.removeRemote", { notAParam: 1 }, -32602)));
});

describe("samples.fetch", () => {
  test("example: Fetch the kick", () => withServer([{"method":"samples.addRemote","params":{"provider":"org.example.store","samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]}}], (s) => expectResult(s, "samples.fetch", {"path":"{tmp}/cloud/kick.wav"}, {"path":"{tmp}/cloud/kick.wav","name":"kick","format":"wav","root":"","folder":"cloud","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"bpm":null,"bpmFrom":"","key":null,"keyFrom":"","type":"one-shot","category":"kick","peak":0,"loudness":0,"overview":[],"favorite":false,"tags":[],"collections":[],"uses":0,"lastUsed":0,"error":"","pack":"","away":true,"fetching":true,"provider":"org.example.store"}, ["/away","/fetching","/provider"])));
  test("emits samples.fetchRequested", () => withServer([{"method":"samples.addRemote","params":{"provider":"org.example.store","samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]}}], (s) => expectEvent(s, "samples.fetch", {"path":"{tmp}/cloud/kick.wav"}, "samples.fetchRequested")));
  test("emits samples.changed", () => withServer([{"method":"samples.addRemote","params":{"provider":"org.example.store","samples":[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]}}], (s) => expectEvent(s, "samples.fetch", {"path":"{tmp}/cloud/kick.wav"}, "samples.changed")));
  test("example: Not an away sample", () => withServer([], (s) => expectError(s, "samples.fetch", {"path":"/no/such/file.wav"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.fetch", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.fetch", { notAParam: 1 }, -32602)));
});

describe("samples.arrived", () => {
  test("example: No file there", () => withServer([], (s) => expectError(s, "samples.arrived", {"path":"/no/such/file.wav"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.arrived", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.arrived", { notAParam: 1 }, -32602)));
});

describe("samples.search", () => {
  test("example: An empty library", () => withServer([], (s) => expectResult(s, "samples.search", {"text":"kick","type":"one-shot"}, {"total":0,"samples":[]}, ["/total"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.search", { notAParam: 1 }, -32602)));
});

describe("samples.get", () => {
  test("example: Not in the library", () => withServer([], (s) => expectError(s, "samples.get", {"path":"/no/such/file.wav"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.get", { notAParam: 1 }, -32602)));
});

describe("samples.update", () => {
  test("example: Not a file", () => withServer([], (s) => expectError(s, "samples.update", {"path":"{tmp}/none.wav","favorite":true}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.update", { notAParam: 1 }, -32602)));
});

describe("samples.facets", () => {
  test("example: An empty library", () => withServer([], (s) => expectResult(s, "samples.facets", {}, {"total":0,"loops":0,"oneShots":0,"favorites":0,"categories":[],"keys":[],"tags":[],"collections":[],"away":0}, ["/total","/collections"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.facets", { notAParam: 1 }, -32602)));
});

describe("samples.renameCollection", () => {
  test("example: No such collection", () => withServer([], (s) => expectResult(s, "samples.renameCollection", {"from":"Old","to":"New"}, {"changed":0}, ["/changed"])));
  test("emits samples.changed", () => withServer([], (s) => expectEvent(s, "samples.renameCollection", {"from":"Old","to":"New"}, "samples.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.renameCollection", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.renameCollection", { notAParam: 1 }, -32602)));
});

describe("samples.preview", () => {
  test("example: No such file", () => withServer([], (s) => expectError(s, "samples.preview", {"path":"{tmp}/none.wav"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.preview", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.preview", { notAParam: 1 }, -32602)));
});

describe("samples.stopPreview", () => {
  test("example: Stop", () => withServer([], (s) => expectResult(s, "samples.stopPreview", {}, {"playing":false,"path":"","seconds":0,"length":0,"speed":1,"loop":false,"fetching":false}, ["/playing"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.stopPreview", { notAParam: 1 }, -32602)));
});

describe("samples.previewState", () => {
  test("example: Nothing playing", () => withServer([], (s) => expectResult(s, "samples.previewState", {}, {"playing":false,"path":"","seconds":0,"length":0,"speed":1,"loop":false,"fetching":false}, ["/playing"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.previewState", { notAParam: 1 }, -32602)));
});

describe("samples.missing", () => {
  test("example: Nothing missing", () => withServer([], (s) => expectResult(s, "samples.missing", {}, {"files":[]}, ["/files"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.missing", { notAParam: 1 }, -32602)));
});

describe("samples.relink", () => {
  test("example: No clip uses it", () => withServer([], (s) => expectError(s, "samples.relink", {"from":"{tmp}/a.wav","to":"{tmp}/b.wav"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "samples.relink", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.relink", { notAParam: 1 }, -32602)));
});

describe("samples.relinkFound", () => {
  test("example: Nothing missing", () => withServer([], (s) => expectResult(s, "samples.relinkFound", {}, {"relinked":0,"remaining":0}, ["/relinked","/remaining"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "samples.relinkFound", { notAParam: 1 }, -32602)));
});

describe("tracks.setMidiOutput", () => {
  test("example: Play the bells on an external synth, channel 2", () => withServer([], (s) => expectResult(s, "tracks.setMidiOutput", {"track":"bells","device":"IAC Driver Bus 1","channel":2}, {"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}],"midiOutput":{"device":"IAC Driver Bus 1","channel":2}}, ["/id","/midiOutput"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.setMidiOutput", {"track":"bells","device":"IAC Driver Bus 1","channel":2}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.setMidiOutput", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.setMidiOutput", { notAParam: 1 }, -32602)));
});

describe("tracks.playNote", () => {
  test("example: Press middle C", () => withServer([], (s) => expectResult(s, "tracks.playNote", {"track":"bells","note":60,"velocity":0.9}, {"note":60,"on":true}, [])));
  test("over OSC: Press middle C", () => withServer([], (s) => expectOscAccepted(s, "tracks.playNote", ["bells",60,0.9])));
  test("example: Let it go", () => withServer([], (s) => expectResult(s, "tracks.playNote", {"track":"bells","note":60,"velocity":0}, {"note":60,"on":false}, [])));
  test("over OSC: Let it go", () => withServer([], (s) => expectOscAccepted(s, "tracks.playNote", ["bells",60,0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.playNote", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.playNote", { notAParam: 1 }, -32602)));
});

describe("racks.get", () => {
  test("example: Read a new audio rack", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":1,"kind":"rack","name":"audio"}}], (s) => expectResult(s, "racks.get", {"strip":"drums","slot":1}, {"type":"audio","nextId":2,"chains":[{"id":"c1","name":"Chain 1","devices":[]}],"macros":[{},{},{},{},{},{},{},{}],"errors":{}}, ["/type","/chains/0/id"])));
  test("over OSC: Read a new audio rack", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":1,"kind":"rack","name":"audio"}}], (s) => expectOscAccepted(s, "racks.get", ["drums",1])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "racks.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "racks.get", { notAParam: 1 }, -32602)));
});

describe("racks.set", () => {
  test("example: A dry chain and a wet chain picked by the chain selector", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":1,"kind":"rack","name":"audio"}}], (s) => expectResult(s, "racks.set", {"strip":"drums","slot":1,"rack":{"type":"audio","chains":[{"id":"c1","name":"Dry","devices":[]},{"id":"c2","name":"Wet","select":[64,127],"devices":[]}],"macros":[{"name":"Space"}]}}, {"type":"audio","nextId":3,"chains":[{"id":"c1","name":"Dry","devices":[]},{"id":"c2","name":"Wet","select":[64,127],"devices":[]}],"macros":[{"name":"Space"}],"errors":{}}, ["/chains/1/id","/chains/1/select","/macros/0/name"])));
  test("emits slot.changed", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":1,"kind":"rack","name":"audio"}}], (s) => expectEvent(s, "racks.set", {"strip":"drums","slot":1,"rack":{"type":"audio","chains":[{"id":"c1","name":"Dry","devices":[]},{"id":"c2","name":"Wet","select":[64,127],"devices":[]}],"macros":[{"name":"Space"}]}}, "slot.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "racks.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "racks.set", { notAParam: 1 }, -32602)));
});

describe("racks.group", () => {
  test("example: Wrap the synth in an instrument rack", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":0,"kind":"builtin","name":"synth"}}], (s) => expectResult(s, "racks.group", {"strip":"drums","slot":0}, {"type":"instrument","nextId":3,"chains":[{"id":"c1","name":"Chain 1","devices":[{"id":"d2","spec":{"kind":"builtin","name":"synth"}}]}],"macros":[{},{},{},{},{},{},{},{}],"errors":{}}, ["/type","/chains/0/devices/0/spec/kind","/chains/0/devices/0/spec/name"])));
  test("emits slot.changed", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":0,"kind":"builtin","name":"synth"}}], (s) => expectEvent(s, "racks.group", {"strip":"drums","slot":0}, "slot.changed")));
  test("over OSC: Wrap the synth in an instrument rack", () => withServer([{"method":"slots.set","params":{"track":"drums","slot":0,"kind":"builtin","name":"synth"}}], (s) => expectOscAccepted(s, "racks.group", ["drums",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "racks.group", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "racks.group", { notAParam: 1 }, -32602)));
});

describe("racks.presets", () => {
  test("example: The audio racks", () => withServer([], (s) => expectResult(s, "racks.presets", {"type":"audio"}, {"presets":[{"description":"An amp with a bit crusher after it. Drive pushes the amp, Dirt lowers the bits, Bright opens the top.","name":"Crunch","rack":{"chains":[{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/amp.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/crush.dsp"}}],"id":"c1","name":"Crunch"}],"macros":[{"maps":[{"device":"d1","max":0.9,"min":0.15,"param":"gain"},{"device":"d1","max":-9,"min":0,"param":"level"}],"name":"Drive"},{"maps":[{"device":"d2","max":0.7,"min":0,"param":"mix"},{"device":"d2","max":5,"min":12,"param":"bits"}],"name":"Dirt"},{"maps":[{"device":"d1","max":0.85,"min":0.3,"param":"treble"},{"device":"d1","max":0.7,"min":0.1,"param":"presence"}],"name":"Bright"}],"type":"audio"},"type":"audio"},{"description":"A compressor and an EQ for a group or the mix. Squeeze presses harder, Air and Weight lift the top and the bottom.","name":"Glue","rack":{"chains":[{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/compressor.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/eq.dsp"}}],"id":"c1","name":"Glue"}],"macros":[{"maps":[{"device":"d1","max":-30,"min":-6,"param":"threshold"},{"device":"d1","max":8,"min":0,"param":"makeup"}],"name":"Squeeze"},{"maps":[{"device":"d2","max":6,"min":0,"param":"high gain"}],"name":"Air"},{"maps":[{"device":"d2","max":6,"min":0,"param":"low gain"}],"name":"Weight"}],"type":"audio"},"type":"audio"},{"description":"A compressor into a bass enhancer for a bass part. Tight evens the notes out, Growl adds harmonics a small speaker can play, Depth brings up the bottom octave.","name":"Low end","rack":{"chains":[{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/compressor.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/bassenhancer.dsp"}}],"id":"c1","name":"Low end"}],"macros":[{"maps":[{"device":"d1","max":-28,"min":-8,"param":"threshold"},{"device":"d1","max":6,"min":0,"param":"makeup"}],"name":"Tight"},{"maps":[{"device":"d2","max":0.9,"min":0.1,"param":"drive"}],"name":"Growl"},{"maps":[{"device":"d2","max":0.8,"min":0.1,"param":"amount"}],"name":"Depth"}],"type":"audio"},"type":"audio"},{"description":"A short reverb with the mud taken out below it, for a piano or a guitar. Amount brings the room up, Size makes it larger, Warmth darkens its tail.","name":"Room","rack":{"chains":[{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/eq.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/reverb.dsp"}}],"id":"c1","name":"Room"}],"macros":[{"maps":[{"device":"d2","max":0.4,"min":0.04,"param":"mix"}],"name":"Amount"},{"maps":[{"device":"d2","max":2.4,"min":0.4,"param":"decay"},{"device":"d2","max":45,"min":20,"param":"predelay"}],"name":"Size"},{"maps":[{"device":"d2","max":3000,"min":12000,"param":"damping"},{"device":"d1","max":140,"min":60,"param":"low cut"}],"name":"Warmth"}],"type":"audio"},"type":"audio"},{"description":"An echo into a reverb. Space opens the room, Echo brings the repeats up.","name":"Space","rack":{"chains":[{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/delay.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/reverb.dsp"}}],"id":"c1","name":"Space"}],"macros":[{"maps":[{"device":"d2","max":0.6,"min":0.05,"param":"mix"},{"device":"d2","max":5,"min":0.8,"param":"decay"}],"name":"Space"},{"maps":[{"device":"d1","max":0.5,"min":0,"param":"mix"},{"device":"d1","max":0.7,"min":0.2,"param":"feedback"}],"name":"Echo"},{"maps":[{"device":"d1","max":12000,"min":1500,"param":"tone"},{"device":"d2","max":14000,"min":2500,"param":"damping"}],"name":"Tone"}],"type":"audio"},"type":"audio"},{"description":"The sound as it is beside a chorused copy with its own reverb. Width brings the second chain up.","name":"Wide beside dry","rack":{"chains":[{"devices":[],"id":"c1","name":"Dry"},{"devices":[{"id":"d1","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/chorus.dsp"}},{"id":"d2","spec":{"kind":"faust","path":"/home/claude/mainspring/modules/effects/reverb.dsp"}}],"id":"c2","name":"Wide"}],"macros":[{"maps":[{"device":"d1","max":0.9,"min":0.2,"param":"depth"},{"device":"d1","max":1,"min":0.5,"param":"spread"}],"name":"Width"},{"maps":[{"device":"d2","max":0.5,"min":0,"param":"mix"}],"name":"Room"}],"type":"audio"},"type":"audio"}]}, ["/presets/0/name","/presets/0/type"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "racks.presets", { notAParam: 1 }, -32602)));
});

describe("midifx.list", () => {
  test("example: The bells start with none", () => withServer([], (s) => expectResult(s, "midifx.list", {"track":"bells"}, {"effects":[]}, ["/effects"])));
  test("over OSC: The bells start with none", () => withServer([], (s) => expectOscAccepted(s, "midifx.list", ["bells"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.list", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.list", { notAParam: 1 }, -32602)));
});

describe("midifx.add", () => {
  test("example: Arpeggiate the bells", () => withServer([], (s) => expectResult(s, "midifx.add", {"track":"bells","kind":"builtin","name":"arpeggiator"}, {"index":0,"kind":"builtin","name":"arpeggiator","loaded":"Arpeggiator","loading":false,"error":"","bypass":false,"params":[{"id":"pattern","name":"Pattern","min":0,"max":8,"default":0,"value":0,"choices":["Up","Down","Up and down","Random","As played","Converge","Diverge","Thumb","Chord"]},{"id":"rate","name":"Rate","min":0,"max":9,"default":3,"value":3,"choices":["1/4","1/8","1/8 triplet","1/16","1/16 triplet","1/32","1/2","1/8 dotted","1/16 dotted","1/32 triplet"]},{"id":"octaves","name":"Octaves","min":1,"max":4,"default":1,"value":1},{"id":"gate","name":"Gate","min":0.05,"max":1,"default":0.5,"value":0.5},{"id":"latch","name":"Latch","min":0,"max":1,"default":0,"value":0,"choices":["Off","On"]},{"id":"swing","name":"Swing","min":0,"max":0.75,"default":0,"value":0}]}, ["/index","/kind","/name","/loaded","/params/1/choices"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "midifx.add", {"track":"bells","kind":"builtin","name":"arpeggiator"}, "track.changed")));
  test("over OSC: Arpeggiate the bells", () => withServer([], (s) => expectOscAccepted(s, "midifx.add", ["bells","builtin","arpeggiator"])));
  test("example: A built-in needs a known name", () => withServer([], (s) => expectResult(s, "midifx.add", {"track":"bells","kind":"builtin","name":"nope"}, {"index":0,"kind":"builtin","name":"nope","loaded":"","loading":false,"error":"no built-in instrument or MIDI effect called 'nope'","bypass":false,"params":[]}, ["/error"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "midifx.add", {"track":"bells","kind":"builtin","name":"nope"}, "track.changed")));
  test("over OSC: A built-in needs a known name", () => withServer([], (s) => expectOscAccepted(s, "midifx.add", ["bells","builtin","nope"])));
  test("example: A Wasm MIDI effect from a file", () => withServer([], (s) => expectResult(s, "midifx.add", {"track":"bells","kind":"wasm","path":"{repo}/extensions/midi-effects-pack/modules/transpose.wasm"}, {"index":0,"kind":"wasm","name":"","loaded":"","loading":true,"error":"","bypass":false,"params":[]}, ["/kind"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "midifx.add", {"track":"bells","kind":"wasm","path":"{repo}/extensions/midi-effects-pack/modules/transpose.wasm"}, "track.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.add", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.add", { notAParam: 1 }, -32602)));
});

describe("midifx.set", () => {
  test("example: Swap the arpeggiator for a chord", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectResult(s, "midifx.set", {"track":"bells","index":0,"kind":"builtin","name":"chord"}, {"index":0,"kind":"builtin","name":"chord","loaded":"Chord","loading":false,"error":"","bypass":false,"params":[{"id":"shape","name":"Shape","min":0,"max":13,"default":2,"value":2,"choices":["Octave","Fifth","Major","Minor","Sus2","Sus4","Major 7","Minor 7","Dominant 7","Diminished","Augmented","Fifth and octave","Triad in the key","Seventh in the key"]},{"id":"inversion","name":"Inversion","min":0,"max":3,"default":0,"value":0,"choices":["Root position","First","Second","Third"]}]}, ["/name","/loaded"])));
  test("emits track.changed", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectEvent(s, "midifx.set", {"track":"bells","index":0,"kind":"builtin","name":"chord"}, "track.changed")));
  test("over OSC: Swap the arpeggiator for a chord", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectOscAccepted(s, "midifx.set", ["bells",0,"builtin","chord"])));
  test("example: Nothing there to replace", () => withServer([], (s) => expectError(s, "midifx.set", {"track":"bells","index":3,"kind":"builtin","name":"chord"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.set", { notAParam: 1 }, -32602)));
});

describe("midifx.remove", () => {
  test("example: Remove the arpeggiator", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectResult(s, "midifx.remove", {"track":"bells","index":0}, {"effects":[]}, ["/effects"])));
  test("emits track.changed", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectEvent(s, "midifx.remove", {"track":"bells","index":0}, "track.changed")));
  test("over OSC: Remove the arpeggiator", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectOscAccepted(s, "midifx.remove", ["bells",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.remove", { notAParam: 1 }, -32602)));
});

describe("midifx.move", () => {
  test("example: Put the chord first", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}},{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"chord"}}], (s) => expectResult(s, "midifx.move", {"track":"bells","from":1,"to":0}, {"effects":[{"index":0,"kind":"builtin","name":"chord","loaded":"Chord","loading":false,"error":"","bypass":false,"params":[{"id":"shape","name":"Shape","min":0,"max":13,"default":2,"value":2,"choices":["Octave","Fifth","Major","Minor","Sus2","Sus4","Major 7","Minor 7","Dominant 7","Diminished","Augmented","Fifth and octave","Triad in the key","Seventh in the key"]},{"id":"inversion","name":"Inversion","min":0,"max":3,"default":0,"value":0,"choices":["Root position","First","Second","Third"]}]},{"index":1,"kind":"builtin","name":"arpeggiator","loaded":"Arpeggiator","loading":false,"error":"","bypass":false,"params":[{"id":"pattern","name":"Pattern","min":0,"max":8,"default":0,"value":0,"choices":["Up","Down","Up and down","Random","As played","Converge","Diverge","Thumb","Chord"]},{"id":"rate","name":"Rate","min":0,"max":5,"default":3,"value":3,"choices":["1/4","1/8","1/8 triplet","1/16","1/16 triplet","1/32"]},{"id":"octaves","name":"Octaves","min":1,"max":4,"default":1,"value":1},{"id":"gate","name":"Gate","min":0.05,"max":1,"default":0.5,"value":0.5},{"id":"latch","name":"Latch","min":0,"max":1,"default":0,"value":0,"choices":["Off","On"]}]}]}, ["/effects/0/name","/effects/1/name"])));
  test("emits track.changed", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}},{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"chord"}}], (s) => expectEvent(s, "midifx.move", {"track":"bells","from":1,"to":0}, "track.changed")));
  test("over OSC: Put the chord first", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}},{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"chord"}}], (s) => expectOscAccepted(s, "midifx.move", ["bells",1,0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.move", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.move", { notAParam: 1 }, -32602)));
});

describe("midifx.setBypass", () => {
  test("example: Bypass the arpeggiator", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectResult(s, "midifx.setBypass", {"track":"bells","index":0,"bypass":true}, {"index":0,"kind":"builtin","name":"arpeggiator","loaded":"Arpeggiator","loading":false,"error":"","bypass":true,"params":[{"id":"pattern","name":"Pattern","min":0,"max":8,"default":0,"value":0,"choices":["Up","Down","Up and down","Random","As played","Converge","Diverge","Thumb","Chord"]},{"id":"rate","name":"Rate","min":0,"max":5,"default":3,"value":3,"choices":["1/4","1/8","1/8 triplet","1/16","1/16 triplet","1/32"]},{"id":"octaves","name":"Octaves","min":1,"max":4,"default":1,"value":1},{"id":"gate","name":"Gate","min":0.05,"max":1,"default":0.5,"value":0.5},{"id":"latch","name":"Latch","min":0,"max":1,"default":0,"value":0,"choices":["Off","On"]}]}, ["/bypass"])));
  test("emits track.changed", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectEvent(s, "midifx.setBypass", {"track":"bells","index":0,"bypass":true}, "track.changed")));
  test("over OSC: Bypass the arpeggiator", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectOscAccepted(s, "midifx.setBypass", ["bells",0,true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.setBypass", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.setBypass", { notAParam: 1 }, -32602)));
});

describe("midifx.setParameter", () => {
  test("example: Arpeggiate in eighths", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectResult(s, "midifx.setParameter", {"track":"bells","index":0,"id":"rate","value":1}, {"index":0,"kind":"builtin","name":"arpeggiator","loaded":"Arpeggiator","loading":false,"error":"","bypass":false,"params":[{"id":"pattern","name":"Pattern","min":0,"max":8,"default":0,"value":0,"choices":["Up","Down","Up and down","Random","As played","Converge","Diverge","Thumb","Chord"]},{"id":"rate","name":"Rate","min":0,"max":5,"default":3,"value":1,"choices":["1/4","1/8","1/8 triplet","1/16","1/16 triplet","1/32"]},{"id":"octaves","name":"Octaves","min":1,"max":4,"default":1,"value":1},{"id":"gate","name":"Gate","min":0.05,"max":1,"default":0.5,"value":0.5},{"id":"latch","name":"Latch","min":0,"max":1,"default":0,"value":0,"choices":["Off","On"]}]}, ["/params/1/value"])));
  test("emits track.changed", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectEvent(s, "midifx.setParameter", {"track":"bells","index":0,"id":"rate","value":1}, "track.changed")));
  test("over OSC: Arpeggiate in eighths", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectOscAccepted(s, "midifx.setParameter", ["bells",0,"rate",1])));
  test("example: An unknown parameter is not found", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectError(s, "midifx.setParameter", {"track":"bells","index":0,"id":"nope","value":1}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.setParameter", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.setParameter", { notAParam: 1 }, -32602)));
});

describe("midifx.presets", () => {
  test("example: No such effect", () => withServer([], (s) => expectError(s, "midifx.presets", {"track":"bells","index":0}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.presets", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.presets", { notAParam: 1 }, -32602)));
});

describe("midifx.applyPreset", () => {
  test("example: An unknown preset is not found", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectError(s, "midifx.applyPreset", {"track":"bells","index":0,"name":"No such preset"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.applyPreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.applyPreset", { notAParam: 1 }, -32602)));
});

describe("midifx.savePreset", () => {
  test("example: A name that cannot be a file's name", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectError(s, "midifx.savePreset", {"track":"bells","index":0,"name":"a/b"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.savePreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.savePreset", { notAParam: 1 }, -32602)));
});

describe("midifx.removePreset", () => {
  test("example: An unknown preset is not found", () => withServer([{"method":"midifx.add","params":{"track":"bells","kind":"builtin","name":"arpeggiator"}}], (s) => expectError(s, "midifx.removePreset", {"track":"bells","index":0,"name":"No such preset"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "midifx.removePreset", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.removePreset", { notAParam: 1 }, -32602)));
});

describe("midifx.catalog", () => {
  test("example: The built-in arpeggiator comes first", () => withServer([], (s) => expectResult(s, "midifx.catalog", {}, {"effects":[{"kind":"builtin","name":"arpeggiator","title":"Arpeggiator","description":"Plays held notes one at a time in a pattern, synced to the track's clock.","source":"built-in","path":"","from":""}]}, ["/effects/0/name","/effects/0/kind"])));
  test("over OSC: The built-in arpeggiator comes first", () => withServer([], (s) => expectOscAccepted(s, "midifx.catalog", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "midifx.catalog", { notAParam: 1 }, -32602)));
});

describe("mixer.setAutomationMode", () => {
  test("example: Record the bells' fader by touch", () => withServer([], (s) => expectResult(s, "mixer.setAutomationMode", {"strip":"bells","mode":"touch"}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0,"automationMode":"touch"}, ["/automationMode"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setAutomationMode", {"strip":"bells","mode":"touch"}, "mixer.changed")));
  test("over OSC: Record the bells' fader by touch", () => withServer([], (s) => expectOscAccepted(s, "mixer.setAutomationMode", ["bells","touch"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationMode", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationMode", { notAParam: 1 }, -32602)));
});

describe("mixer.reenableAutomation", () => {
  test("example: Hand the bells' fader back to its lane", () => withServer([{"method":"mixer.setAutomation","params":{"strip":"bells","target":"gain","points":[{"quarter":0,"value":0.2},{"quarter":2,"value":1}]}},{"method":"mixer.setControl","params":{"strip":"bells","control":"gain","value":0.5}}], (s) => expectResult(s, "mixer.reenableAutomation", {}, {"reenabled":true}, ["/reenabled"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.setAutomation","params":{"strip":"bells","target":"gain","points":[{"quarter":0,"value":0.2},{"quarter":2,"value":1}]}},{"method":"mixer.setControl","params":{"strip":"bells","control":"gain","value":0.5}}], (s) => expectEvent(s, "mixer.reenableAutomation", {}, "mixer.changed")));
  test("over OSC: Hand the bells' fader back to its lane", () => withServer([{"method":"mixer.setAutomation","params":{"strip":"bells","target":"gain","points":[{"quarter":0,"value":0.2},{"quarter":2,"value":1}]}},{"method":"mixer.setControl","params":{"strip":"bells","control":"gain","value":0.5}}], (s) => expectOscAccepted(s, "mixer.reenableAutomation", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.reenableAutomation", { notAParam: 1 }, -32602)));
});

describe("mixer.touchControl", () => {
  test("example: Grab the bells' fader", () => withServer([], (s) => expectResult(s, "mixer.touchControl", {"strip":"bells","target":"gain","down":true}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0}, ["/strip"])));
  test("over OSC: Grab the bells' fader", () => withServer([], (s) => expectOscAccepted(s, "mixer.touchControl", ["bells","gain",true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.touchControl", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.touchControl", { notAParam: 1 }, -32602)));
});

describe("mixer.shiftAutomation", () => {
  test("example: Move the bells' automation in the first bar a bar later", () => withServer([{"method":"mixer.setAutomation","params":{"strip":"bells","target":"gain","points":[{"quarter":0,"value":0.2},{"quarter":2,"value":1}]}}], (s) => expectResult(s, "mixer.shiftAutomation", {"strip":"bells","from":0,"to":4,"delta":4}, {"strip":"bells","output":"main","sends":[{"index":0,"bus":"","level":0,"preFader":false},{"index":1,"bus":"","level":0,"preFader":false},{"index":2,"bus":"","level":0,"preFader":false},{"index":3,"bus":"","level":0,"preFader":false}],"automationEnabled":true,"automation":[],"latency":0}, ["/strip"])));
  test("emits mixer.changed", () => withServer([{"method":"mixer.setAutomation","params":{"strip":"bells","target":"gain","points":[{"quarter":0,"value":0.2},{"quarter":2,"value":1}]}}], (s) => expectEvent(s, "mixer.shiftAutomation", {"strip":"bells","from":0,"to":4,"delta":4}, "mixer.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.shiftAutomation", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.shiftAutomation", { notAParam: 1 }, -32602)));
});

describe("mixer.setAutomationFollowsClips", () => {
  test("example: Keep automation where it is when clips move", () => withServer([], (s) => expectResult(s, "mixer.setAutomationFollowsClips", {"on":false}, {"latency":0,"mixTarget":"out:1-2","buses":[{"id":"main","name":"Main","output":"out:1-2","gain":1,"pan":0,"muted":false,"clock":"a","peak":0,"slots":[{"index":0,"kind":"","name":"","loaded":"","error":""},{"index":1,"kind":"","name":"","loaded":"","error":""},{"index":2,"kind":"","name":"","loaded":"","error":""},{"index":3,"kind":"","name":"","loaded":"","error":""}]}],"groups":[{"id":"main","name":"Main","kind":"sum","link":false,"members":["drums","bells"],"output":"out:1-2","port":"","gain":1,"pan":0,"muted":false,"intensity":1,"colour":0,"holdsAudio":true,"holdsSignal":false,"clock":"a"}],"automationFollowsClips":false}, ["/automationFollowsClips"])));
  test("emits mixer.changed", () => withServer([], (s) => expectEvent(s, "mixer.setAutomationFollowsClips", {"on":false}, "mixer.changed")));
  test("over OSC: Keep automation where it is when clips move", () => withServer([], (s) => expectOscAccepted(s, "mixer.setAutomationFollowsClips", [false])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationFollowsClips", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "mixer.setAutomationFollowsClips", { notAParam: 1 }, -32602)));
});

describe("transport.setQuantize", () => {
  test("example: Jumps wait for the next bar", () => withServer([], (s) => expectResult(s, "transport.setQuantize", {"quantize":"1bar"}, {"playing":false,"recording":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0,"loop":{"enabled":false,"startSeconds":0,"endSeconds":0},"quantize":"1bar","pending":null}, ["/quantize"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.setQuantize", {"quantize":"1bar"}, "transport.changed")));
  test("over OSC: Jumps wait for the next bar", () => withServer([], (s) => expectOscAccepted(s, "transport.setQuantize", ["1bar"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "transport.setQuantize", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.setQuantize", { notAParam: 1 }, -32602)));
});

describe("cues.list", () => {
  test("example: No cues yet", () => withServer([], (s) => expectResult(s, "cues.list", {}, {"cues":[],"state":{"current":null,"queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":0,"startSeconds":null,"endSeconds":null}}, ["/cues"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.list", { notAParam: 1 }, -32602)));
});

describe("cues.add", () => {
  test("example: Cue the verse", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectResult(s, "cues.add", {"marker":"m1"}, {"id":"q1","marker":"m1","end":null,"name":null,"title":"Verse","follow":"next","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":8,"endSeconds":24}, ["/title","/startSeconds","/endSeconds","/follow"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectEvent(s, "cues.add", {"marker":"m1"}, "cues.changed")));
  test("example: Vamp the chorus", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectResult(s, "cues.add", {"marker":"m2","follow":"loop"}, {"id":"q1","marker":"m2","end":null,"name":null,"title":"Chorus","follow":"loop","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":24,"endSeconds":null}, ["/follow","/endSeconds"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectEvent(s, "cues.add", {"marker":"m2","follow":"loop"}, "cues.changed")));
  test("example: An unknown marker is not found", () => withServer([], (s) => expectError(s, "cues.add", {"marker":"m9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "cues.add", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.add", { notAParam: 1 }, -32602)));
});

describe("cues.update", () => {
  test("example: Stop after the verse, wait 4 seconds, then play on", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.add","params":{"marker":"m1"}}], (s) => expectResult(s, "cues.update", {"id":"q1","follow":"wait","wait":4}, {"id":"q1","marker":"m1","end":null,"name":null,"title":"Verse","follow":"wait","wait":4,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":8,"endSeconds":24}, ["/follow","/wait"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.add","params":{"marker":"m1"}}], (s) => expectEvent(s, "cues.update", {"id":"q1","follow":"wait","wait":4}, "cues.changed")));
  test("example: An unknown cue is not found", () => withServer([], (s) => expectError(s, "cues.update", {"id":"q9","follow":"stop"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "cues.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.update", { notAParam: 1 }, -32602)));
});

describe("cues.remove", () => {
  test("example: Remove a cue", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.add","params":{"marker":"m1"}}], (s) => expectResult(s, "cues.remove", {"id":"q1"}, {"removed":"q1"}, ["/removed"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.add","params":{"marker":"m1"}}], (s) => expectEvent(s, "cues.remove", {"id":"q1"}, "cues.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "cues.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.remove", { notAParam: 1 }, -32602)));
});

describe("cues.move", () => {
  test("example: Play the chorus first", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectResult(s, "cues.move", {"id":"q2","index":0}, {"cues":[{"id":"q2","marker":"m2","end":null,"name":null,"title":"Chorus","follow":"next","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":24,"endSeconds":null},{"id":"q1","marker":"m1","end":null,"name":null,"title":"Verse","follow":"next","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":8,"endSeconds":24}],"state":{"current":null,"queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":0,"startSeconds":null,"endSeconds":null}}, ["/cues/0/id","/cues/1/id"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectEvent(s, "cues.move", {"id":"q2","index":0}, "cues.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "cues.move", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.move", { notAParam: 1 }, -32602)));
});

describe("cues.fromMarkers", () => {
  test("example: Cue every marker", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectResult(s, "cues.fromMarkers", {}, {"cues":[{"id":"q1","marker":"m1","end":null,"name":null,"title":"Verse","follow":"next","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":8,"endSeconds":24},{"id":"q2","marker":"m2","end":null,"name":null,"title":"Chorus","follow":"next","wait":0,"skip":false,"loopFrom":null,"loopTo":null,"startSeconds":24,"endSeconds":null}],"state":{"current":null,"queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":0,"startSeconds":null,"endSeconds":null}}, ["/cues/0/title","/cues/1/title","/cues/0/endSeconds"])));
  test("emits cues.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}}], (s) => expectEvent(s, "cues.fromMarkers", {}, "cues.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.fromMarkers", { notAParam: 1 }, -32602)));
});

describe("cues.get", () => {
  test("example: Outside every cue", () => withServer([], (s) => expectResult(s, "cues.get", {}, {"current":null,"queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":0,"startSeconds":null,"endSeconds":null}, ["/current","/playing"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.get", { notAParam: 1 }, -32602)));
});

describe("cues.go", () => {
  test("example: Go from the top", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectResult(s, "cues.go", {}, {"current":"q1","queued":null,"queuedWhen":null,"waitLeft":null,"playing":true,"positionSeconds":8,"startSeconds":8,"endSeconds":24}, ["/current","/playing"])));
  test("emits cues.state", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectEvent(s, "cues.go", {}, "cues.state")));
  test("emits transport.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectEvent(s, "cues.go", {}, "transport.changed")));
  test("over OSC: Go from the top", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectOscAccepted(s, "cues.go", [])));
  test("example: An empty list can't go", () => withServer([], (s) => expectError(s, "cues.go", {}, 1004)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.go", { notAParam: 1 }, -32602)));
});

describe("cues.jump", () => {
  test("example: Stand ready at the chorus", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectResult(s, "cues.jump", {"cue":"q2","play":false}, {"current":"q2","queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":24,"startSeconds":24,"endSeconds":null}, ["/current","/playing","/positionSeconds"])));
  test("emits cues.state", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectEvent(s, "cues.jump", {"cue":"q2","play":false}, "cues.state")));
  test("emits transport.changed", () => withServer([{"method":"markers.add","params":{"seconds":8,"name":"Verse"}},{"method":"markers.add","params":{"seconds":24,"name":"Chorus"}},{"method":"cues.fromMarkers","params":{}}], (s) => expectEvent(s, "cues.jump", {"cue":"q2","play":false}, "transport.changed")));
  test("example: An unknown cue is not found", () => withServer([], (s) => expectError(s, "cues.jump", {"cue":"q9"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "cues.jump", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.jump", { notAParam: 1 }, -32602)));
});

describe("cues.cancel", () => {
  test("example: Nothing to cancel", () => withServer([], (s) => expectResult(s, "cues.cancel", {}, {"current":null,"queued":null,"queuedWhen":null,"waitLeft":null,"playing":false,"positionSeconds":0,"startSeconds":null,"endSeconds":null}, ["/queued","/waitLeft"])));
  test("over OSC: Nothing to cancel", () => withServer([], (s) => expectOscAccepted(s, "cues.cancel", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "cues.cancel", { notAParam: 1 }, -32602)));
});

describe("drums.get", () => {
  test("example: The kick is pad 0, bottom-left", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.get", {"track":"bells"}, {"track":"bells","slot":0,"name":"Boom","banks":1,"volume":0,"pads":[{"index":0,"bank":0,"row":0,"column":0,"note":36,"label":"Kick","shade":"#e11d48","source":"synth","model":"kick","character":"analog","light":"ready","hits":0,"playing":0}]}, ["/name","/banks","/pads/0/note","/pads/0/model","/pads/0/row","/pads/0/column"])));
  test("over OSC: The kick is pad 0, bottom-left", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectOscAccepted(s, "drums.get", ["bells"])));
  test("example: A track without a drum rack", () => withServer([], (s) => expectError(s, "drums.get", {"track":"bells"}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "drums.get", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.get", { notAParam: 1 }, -32602)));
});

describe("drums.set", () => {
  test("example: Load the punchy kit", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.set", {"track":"bells","preset":"punch"}, {"track":"bells","slot":0,"name":"Punch","banks":1,"volume":0,"pads":[{"index":0,"bank":0,"row":0,"column":0,"note":36,"label":"Kick","shade":"#e11d48","source":"synth","model":"kick","character":"punch","light":"ready","hits":0,"playing":0}]}, ["/name","/pads/0/character"])));
  test("emits slot.changed", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectEvent(s, "drums.set", {"track":"bells","preset":"punch"}, "slot.changed")));
  test("over OSC: Load the punchy kit", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectOscAccepted(s, "drums.set", ["bells","punch"])));
  test("example: Two banks of empty pads", () => withServer([], (s) => expectResult(s, "drums.set", {"track":"bells","kit":{"name":"Mine","banks":2}}, {"track":"bells","slot":0,"name":"Mine","banks":2,"volume":0,"pads":[]}, ["/name","/banks"])));
  test("emits slot.changed", () => withServer([], (s) => expectEvent(s, "drums.set", {"track":"bells","kit":{"name":"Mine","banks":2}}, "slot.changed")));
  test("example: An unknown kit", () => withServer([], (s) => expectError(s, "drums.set", {"track":"bells","preset":"nope"}, 1004)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "drums.set", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.set", { notAParam: 1 }, -32602)));
});

describe("drums.setPad", () => {
  test("example: Rename the clap and put it in choke group 2", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.setPad", {"track":"bells","pad":3,"change":{"name":"Big clap","choke":2}}, {"index":3,"bank":0,"row":0,"column":3,"note":39,"label":"Big clap","name":"Big clap","shade":"#eab308","source":"synth","model":"clap","choke":2,"light":"ready","hits":0,"playing":0}, ["/label","/choke","/row","/column"])));
  test("example: Tune the kick down", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.setPad", {"track":"bells","pad":0,"change":{"tune":-3}}, {"index":0,"bank":0,"row":0,"column":0,"note":36,"label":"Kick","shade":"#e11d48","source":"synth","model":"kick","character":"analog","light":"ready","hits":0,"playing":0,"tune":-3}, ["/tune"])));
  test("example: Put a tuner on the kick alone", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.setPad", {"track":"bells","pad":0,"change":{"effects":[{"kind":"builtin","name":"tuner"}]}}, {"index":0,"bank":0,"row":0,"column":0,"note":36,"label":"Kick","shade":"#e11d48","source":"synth","model":"kick","character":"analog","light":"ready","hits":0,"playing":0,"effects":[{"kind":"builtin","name":"tuner"}]}, ["/effects/0/name"])));
  test("example: No pad 40 in one bank", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectError(s, "drums.setPad", {"track":"bells","pad":40,"change":{"tune":1}}, 1001)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "drums.setPad", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.setPad", { notAParam: 1 }, -32602)));
});

describe("drums.hit", () => {
  test("example: Hit the snare", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.hit", {"track":"bells","pad":2,"velocity":1}, {"pad":2}, [])));
  test("over OSC: Hit the snare", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectOscAccepted(s, "drums.hit", ["bells",2,1])));
  test("example: Hit whatever is on note 42", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.hit", {"track":"bells","note":42}, {"pad":4}, [])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "drums.hit", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.hit", { notAParam: 1 }, -32602)));
});

describe("drums.lights", () => {
  test("example: All ready", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectResult(s, "drums.lights", {"track":"bells"}, {"track":"bells","slot":0,"pads":[{"index":0,"light":"ready","hits":0,"playing":0,"shade":"#e11d48"}]}, ["/pads/0/light"])));
  test("over OSC: All ready", () => withServer([{"method":"slots.set","params":{"track":"bells","slot":0,"kind":"drums","code":"boom"}}], (s) => expectOscAccepted(s, "drums.lights", ["bells"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "drums.lights", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.lights", { notAParam: 1 }, -32602)));
});

describe("drums.catalog", () => {
  test("example: Kick first", () => withServer([], (s) => expectResult(s, "drums.catalog", {}, {"voices":[{"id":"kick","name":"Kick","note":36,"colour":"#e11d48"}],"characters":["analog","punch","tight","digital","vintage"],"kits":[{"id":"boom","name":"Boom","description":""}]}, ["/voices/0/id","/characters","/kits/0/id"])));
  test("over OSC: Kick first", () => withServer([], (s) => expectOscAccepted(s, "drums.catalog", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "drums.catalog", { notAParam: 1 }, -32602)));
});

describe('protocol', () => {
  test('unknown methods are refused', () => withServer([], (s) => expectError(s, 'no.suchMethod', {}, -32601)));
});
