import test, { afterEach } from "node:test";
import assert from "node:assert/strict";
import { existsSync } from "node:fs";
test("localization exposes Simplified, Traditional, and English UI text", async () => {
  assert.ok(existsSync(new URL("../localization.js", import.meta.url)), "localization module exists");
  const { setLanguage, getLanguage, t } = await import("../localization.js");
  assert.equal(getLanguage(), "zh-CN");
  assert.equal(t("设置", "Settings"), "设置");
  assert.equal(setLanguage("en"), "en");
  assert.equal(getLanguage(), "en");
  assert.equal(t("设置", "Settings"), "Settings");
  assert.equal(t("用户原文"), "用户原文");
  assert.equal(setLanguage("zh-TW"), "zh-TW");
  assert.equal(t("设置", "Settings"), "設置");
  assert.equal(t("开机启动"), "開機啟動");
  for (const language of ["en-US", "zh", "", null, undefined, {}, "__proto__"]) {
    assert.equal(setLanguage(language), "zh-CN");
    assert.equal(getLanguage(), "zh-CN");
  }
  setLanguage("en");
  assert.equal(setLanguage("zh-CN"), "zh-CN");
  assert.equal(t("设置", "Settings"), "设置");
});
