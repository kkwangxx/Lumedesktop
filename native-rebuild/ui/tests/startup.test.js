import assert from "node:assert/strict";
import { test } from "node:test";
import { prepareInitialView } from "../startup.js";

function deferred() {
  let resolve, reject;
  const promise = new Promise((yes, no) => { resolve = yes; reject = no; });
  return { promise, resolve, reject };
}
function fixture() {
  const font = deferred(), image = deferred(), frames = [], decoded = [];
  const preview = {
    style: {},
    getAnimations: () => [{ finish() { preview.finished = true; } }],
  };
  const root = {
    ownerDocument: {
      fonts: { ready: font.promise },
      defaultView: {
        Image: class {
          set src(value) { decoded.push(value); }
          decode() { return image.promise; }
        },
        getComputedStyle: () => ({
          getPropertyValue: () => 'url("assets/initial wallpaper.webp")',
        }),
        requestAnimationFrame(callback) { frames.push(callback); },
      },
    },
    querySelectorAll(selector) { return selector === "img" ? [] : [preview]; },
  };
  return { root, preview, font, image, frames, decoded };
}
async function microtasks() { for (let i = 0; i < 8; i++) await Promise.resolve(); }
test("first-view readiness waits for fonts and two frames", async () => {
  const state = fixture();
  let ready = false;
  const preparation = prepareInitialView(state.root).then(() => { ready = true; });
  await microtasks();
  assert.equal(ready, false);
  state.font.resolve();
  await microtasks();
  assert.equal(ready, false);
  assert.equal(state.frames.length, 1);
  state.frames.shift()(16);
  await microtasks();
  assert.equal(ready, false);
  assert.equal(state.frames.length, 1);
  state.frames.shift()(32);
  await preparation;
  assert.equal(ready, true);
});

test("ordinary inline images also finish decoding before first show", async () => {
  const state = fixture(), inline = deferred();
  state.root.querySelectorAll = selector => selector === "img" ? [{ decode: () => inline.promise }] : [];
  const preparation = prepareInitialView(state.root);
  state.font.resolve();
  await microtasks();
  assert.equal(state.frames.length, 0);
  inline.resolve();
  await microtasks();
  state.frames.shift()(16);
  await microtasks();
  state.frames.shift()(32);
  await preparation;
});
