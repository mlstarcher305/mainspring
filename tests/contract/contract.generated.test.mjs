// Generated from api/mainspring.openrpc.json by tools/apigen (gen-contract.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
import { describe, test } from 'node:test';
import { withServer, expectResult, expectError, expectEvent, expectOscAccepted } from './harness.mjs';

describe("session.hello", () => {
  test("example: Say hello", () => withServer([], (s) => expectResult(s, "session.hello", {"client":"my-script"}, {"app":"Mainspring","appVersion":"0.1.0","apiVersion":"0.1.0","sampleRate":48000,"capabilities":[]}, ["/app","/apiVersion"])));
  test("over OSC: Say hello", () => withServer([], (s) => expectOscAccepted(s, "session.hello", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "session.hello", { notAParam: 1 }, -32602)));
});

describe("transport.play", () => {
  test("example: Play", () => withServer([], (s) => expectResult(s, "transport.play", {}, {"playing":true,"sampleRate":48000,"positionSamples":0,"positionSeconds":0}, ["/playing"])));
  test("emits transport.changed", () => withServer([], (s) => expectEvent(s, "transport.play", {}, "transport.changed")));
  test("emits clocks.tick", () => withServer([], (s) => expectEvent(s, "transport.play", {}, "clocks.tick")));
  test("over OSC: Play", () => withServer([], (s) => expectOscAccepted(s, "transport.play", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.play", { notAParam: 1 }, -32602)));
});

describe("transport.stop", () => {
  test("example: Stop", () => withServer([{"method":"transport.play","params":{}}], (s) => expectResult(s, "transport.stop", {}, {"playing":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0}, ["/playing"])));
  test("emits transport.changed", () => withServer([{"method":"transport.play","params":{}}], (s) => expectEvent(s, "transport.stop", {}, "transport.changed")));
  test("over OSC: Stop", () => withServer([{"method":"transport.play","params":{}}], (s) => expectOscAccepted(s, "transport.stop", [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.stop", { notAParam: 1 }, -32602)));
});

describe("transport.get", () => {
  test("example: Read the transport", () => withServer([], (s) => expectResult(s, "transport.get", {}, {"playing":false,"sampleRate":48000,"positionSamples":0,"positionSeconds":0}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "transport.get", { notAParam: 1 }, -32602)));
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
  test("example: Lock b to a at 3:4", () => withServer([], (s) => expectResult(s, "clocks.link", {"clock":"b","parent":"a","ratio":0.75}, {"id":"b","bpm":90,"meter":{"numerator":7,"denominator":8},"link":null,"quarter":0,"bar":1,"beat":1}, ["/id"])));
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
  test("example: List tracks", () => withServer([], (s) => expectResult(s, "tracks.list", {}, {"tracks":[{"id":"drums","clock":"a","gain":0.8,"pan":0,"muted":false},{"id":"bells","clock":"b","gain":0.8,"pan":0,"muted":false}]}, [])));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.list", { notAParam: 1 }, -32602)));
});

describe("tracks.update", () => {
  test("example: Mute the bells", () => withServer([], (s) => expectResult(s, "tracks.update", {"track":"bells","muted":true}, {"id":"bells","clock":"b","gain":0.8,"pan":0,"muted":true}, ["/id","/muted"])));
  test("emits tracks.changed", () => withServer([], (s) => expectEvent(s, "tracks.update", {"track":"bells","muted":true}, "tracks.changed")));
  test("over OSC: Mute the bells", () => withServer([], (s) => expectOscAccepted(s, "tracks.update", ["bells",null,null,true])));
  test('missing required params are refused', () => withServer([], (s) => expectError(s, "tracks.update", {}, -32602)));
  test('unknown params are refused', () => withServer([], (s) => expectError(s, "tracks.update", { notAParam: 1 }, -32602)));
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
