import { GEAR_ICON_PATH } from "./icons.js";
import { t } from "./localization.js";

export function mountTitlebar(host, bridge, onSettings) {
  host.innerHTML = `<div data-lume-shared-titlebar data-visible="true">
    <div class="lume-titlebar__drag"></div>
    <div class="lume-titlebar__controls">
      <button class="lume-titlebar__button lume-titlebar__launcher" data-titlebar-settings>
        <svg class="svg-inline--fa" viewBox="0 0 512 512" aria-hidden="true"><path fill="currentColor" d="${GEAR_ICON_PATH}"/></svg>
      </button>
      ${[["minimize","\uE921"],["maximize","\uE922"],["close","\uE8BB"]].map(([action,glyph]) =>
        `<button class="lume-titlebar__button lume-titlebar__window lume-titlebar__${action}" data-window="${action}">
          <span class="lume-titlebar__window-glyph" aria-hidden="true">${glyph}</span>
        </button>`).join("")}
    </div>
  </div>`;
  let fullscreen = false;
  const events = new AbortController();
  const settings = host.querySelector("[data-titlebar-settings]");
  const controls = host.querySelectorAll("[data-window]");
  function update(value = fullscreen) {
    fullscreen = value;
    const labels = {
      minimize: t("最小化","Minimize"),
      maximize: fullscreen ? t("还原","Restore") : t("全屏","Fullscreen"),
      close: t("关闭","Close"),
    };
    settings.ariaLabel = settings.title = t("设置","Settings");
    for (const button of controls) {
      button.ariaLabel = button.title = labels[button.dataset.window];
    }
    host.querySelector(".lume-titlebar__maximize span").textContent = fullscreen ? "\uE923" : "\uE922";
  }
  host.addEventListener("click", event => {
    const button = event.target.closest("button");
    if (button === settings) onSettings();
    else if (button?.dataset.window) bridge.send("window", button.dataset.window);
  }, {signal:events.signal});
  host.querySelector(".lume-titlebar__drag").addEventListener("pointerdown", event => {
    if (event.button === 0 && !fullscreen) bridge.send("window", "drag");
  }, {signal:events.signal});
  return {update, setLanguage:()=>update(), dispose:()=>events.abort()};
}
