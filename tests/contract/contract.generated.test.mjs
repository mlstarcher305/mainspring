// Generated from api/mainspring.openrpc.json by tools/apigen (gen-contract.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
import { describe, test } from 'node:test';
import { withServer, expectResult, expectError, expectEvent, expectOscAccepted } from './harness.mjs';

describe("session.hello", () => {
  test("example: Say hello", () => withServer([], (s) => expectResult(s, "session.hello", {"client":"my-script"}, {"app":"Mainspring","appVersion":"0.1.0","apiVersion":"0.1.0","sampleRate":48000,"capabilities":[],"local":true,"extension":null,"permissions":null}, ["/app","/apiVersion","/local"])));
  test("over OSC: Say hello", () => withServer([], (s) => expectOscAccepted(s, "session.hello", [])));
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
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.add", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.add", { notAParam: 1 }, -32602)));
});

describe("tracks.remove", () => {
  test("example: Remove the bells", () => withServer([], (s) => expectResult(s, "tracks.remove", {"track":"bells"}, {"removed":"bells"}, ["/removed"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.remove", {"track":"bells"}, "tracks.changed")));
  test("over OSC: Remove the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.remove", ["bells"])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.remove", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.remove", { notAParam: 1 }, -32602)));
});

describe("tracks.move", () => {
  test("example: Put the bells first", () => withServer([], (s) => expectResult(s, "tracks.move", {"track":"bells","index":0}, {"tracks":[{"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false},{"id":"drums","name":"drums","kind":"midi","clock":"a","gain":0.8,"pan":0,"muted":false,"solo":false,"armed":false}]}, ["/tracks/0/id"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.move", {"track":"bells","index":0}, "tracks.changed")));
  test("over OSC: Put the bells first", () => withServer([], (s) => expectOscAccepted(s, "tracks.move", ["bells",0])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.move", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.move", { notAParam: 1 }, -32602)));
});

describe("tracks.update", () => {
  test("example: Mute the bells", () => withServer([], (s) => expectResult(s, "tracks.update", {"track":"bells","muted":true}, {"id":"bells","name":"bells","kind":"midi","clock":"b","gain":0.8,"pan":0,"muted":true,"solo":false,"armed":false,"monitor":"auto","input":{"left":-1,"right":-1,"midi":false},"clips":[],"slots":[{"index":0,"kind":"builtin","name":"synth","loaded":"synth","loading":false,"error":"","bypassedForCpu":false},{"index":1,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":2,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":3,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false},{"index":4,"kind":"","name":"","loaded":"","loading":false,"error":"","bypassedForCpu":false}]}, ["/id","/muted"])));
  test("emits track.changed", () => withServer([], (s) => expectEvent(s, "tracks.update", {"track":"bells","muted":true}, "track.changed")));
  test("over OSC: Mute the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.update", ["bells",null,null,true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.update", { notAParam: 1 }, -32602)));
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

describe("project.get", () => {
  test("example: Read the project", () => withServer([], (s) => expectResult(s, "project.get", {}, {"path":"","dirty":false,"sampleRate":48000}, ["/path"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.get", { notAParam: 1 }, -32602)));
});

describe("project.new", () => {
  test("example: New project", () => withServer([], (s) => expectResult(s, "project.new", {}, {"path":"","dirty":false,"sampleRate":48000}, ["/path","/dirty"])));
  test("emits project.changed", () => withServer([], (s) => expectEvent(s, "project.new", {}, "project.changed")));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "project.new", {}, "tracks.changed")));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "project.new", { notAParam: 1 }, -32602)));
});

describe("project.save", () => {
  test("example: Save to a folder", () => withServer([], (s) => expectResult(s, "project.save", {"folder":"{tmp}/my-song"}, {"path":"{tmp}/my-song","dirty":false,"sampleRate":48000}, ["/path","/dirty"])));
  test("emits project.changed", () => withServer([], (s) => expectEvent(s, "project.save", {"folder":"{tmp}/my-song"}, "project.changed")));
  test("example: A folder that cannot be written is refused", () => withServer([], (s) => expectError(s, "project.save", {"folder":"/proc/mainspring-cannot-write-here"}, 1006)));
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

describe("extensions.list", () => {
  test("example: List extensions", () => withServer([], (s) => expectResult(s, "extensions.list", {}, {"extensions":[]}, ["/extensions"])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.list", { notAParam: 1 }, -32602)));
});

describe("extensions.install", () => {
  test("example: Install the step sequencer", () => withServer([], (s) => expectResult(s, "extensions.install", {"path":"{repo}/extensions/step-sequencer"}, {"id":"org.mainspring.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":true,"state":"running","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.mainspring.step-sequencer/","error":""}, ["/id","/enabled","/permissions"])));
  test("emits extensions.changed", () => withServer([], (s) => expectEvent(s, "extensions.install", {"path":"{repo}/extensions/step-sequencer"}, "extensions.changed")));
  test("example: A folder without a manifest is refused", () => withServer([], (s) => expectError(s, "extensions.install", {"path":"/no/such/extension"}, 1008)));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.install", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.install", { notAParam: 1 }, -32602)));
});

describe("extensions.uninstall", () => {
  test("example: Uninstall the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.uninstall", {"extension":"org.mainspring.step-sequencer"}, {"removed":"org.mainspring.step-sequencer"}, ["/removed"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.uninstall", {"extension":"org.mainspring.step-sequencer"}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.uninstall", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.uninstall", { notAParam: 1 }, -32602)));
});

describe("extensions.setEnabled", () => {
  test("example: Disable the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.setEnabled", {"extension":"org.mainspring.step-sequencer","enabled":false}, {"id":"org.mainspring.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":false,"state":"stopped","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.mainspring.step-sequencer/","error":""}, ["/enabled","/state"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.setEnabled", {"extension":"org.mainspring.step-sequencer","enabled":false}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.setEnabled", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.setEnabled", { notAParam: 1 }, -32602)));
});

describe("extensions.restart", () => {
  test("example: Restart the step sequencer", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectResult(s, "extensions.restart", {"extension":"org.mainspring.step-sequencer"}, {"id":"org.mainspring.step-sequencer","name":"Step sequencer","version":"0.1.0","description":"A 16-step drum and note sequencer with its own panel.","path":"{repo}/extensions/step-sequencer","enabled":true,"state":"running","restarts":0,"permissions":["transport","clocks","tracks","clips","slots"],"panel":"/extensions/org.mainspring.step-sequencer/","error":""}, ["/id","/enabled"])));
  test("emits extensions.changed", () => withServer([{"method":"extensions.install","params":{"path":"{repo}/extensions/step-sequencer"}}], (s) => expectEvent(s, "extensions.restart", {"extension":"org.mainspring.step-sequencer"}, "extensions.changed")));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "extensions.restart", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "extensions.restart", { notAParam: 1 }, -32602)));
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

describe('protocol', () => {
  test('unknown methods are refused', () => withServer([], (s) => expectError(s, 'no.suchMethod', {}, -32601)));
});
