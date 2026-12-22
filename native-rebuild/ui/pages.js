import { escapeHTML as h, toggle } from "./dom.js";
import { modules, widgets, localizedItem } from "./catalog.js";
import { t } from "./localization.js";
import { organizerDisplayedEnabled } from "./state.js";
import { organizerStatus } from "./organizer.js";
export function card(item, state, isWidget = false) {
  const display=localizedItem(item);
  const preferences = item.id === "music" ? state.musicDesktop : state[item.id];
  const enabled = item.id === "organizer" ? organizerDisplayedEnabled(state) : !!preferences?.enabled;
  const status = item.id === "clock" ? state.status : state[`${item.id}Status`];
  const pending = item.id === "music" ? !!preferences?.pending :
    status === "saving" || (item.id === "dock" && status === "loading");
  const action = item.id === "clock" ? "toggle" : `${item.id}-toggle`;
  const busyLabel=item.id==='organizer'?`<span class="organizer-pending" data-organizer-pending role="status" ${pending?'':'hidden'}>${pending?h(organizerStatus(state)):''}</span>`:'';
  const control=toggle(enabled, display.title, action, pending);
  const organizerControl=item.id==='organizer'?control.replace('<button ',`<button aria-busy="${pending}" title="${pending?h(organizerStatus(state)):''}" `):control;
  return `<article class="Card" aria-label="${h(display.title)}${isWidget ? t("组件"," widget") : t("模块"," module")}${t("卡片"," card")}"><button class="OpenButton" data-open="${item.id}" aria-label="${h(t(`打开${display.title}设置`,`Open ${display.title} settings`))}"><h3 class="Title">${h(display.title)}</h3><p class="Description">${h(display.description)}</p></button>${isWidget || item.toggle ? `<div class="Toggle">${busyLabel}${organizerControl}</div>` : ""}</article>`;
}

export function home(state, mode = "dock") {
  const modes = [
    ["dock", "Dock", "Dock"],
    ["launchpad", "启动台", "Launchpad"],
    ["widgets", "桌面卡片", "Widgets"],
  ];
  const art = (name) => `<img src="assets/icons/lume-rounded-v1/${name}-default-72.png" alt="" draggable="false">`;
  return `<div class="ExperienceRoot desktop-home">
    <section class="desktop-hero" aria-labelledby="desktop-heading">
      <div class="desktop-hero-copy">
        <div class="desktop-wordmark">Lume</div>
        <h1 id="desktop-heading">${t("让桌面更顺手", "Make your desktop your own.")}</h1>
        <p>${t("常用应用放进 Dock，桌面卡片显示你关心的信息。", "Keep your apps in the Dock and the information you need on your desktop.")}</p>
        <button type="button" class="desktop-settings-link" data-home-settings>${t("配置桌面", "Configure desktop")} <span aria-hidden="true">↓</span></button>
      </div>
      <div class="desktop-showcase" data-home-mode="${mode}">
        <div class="desktop-preview" aria-hidden="true">
          <div class="desktop-preview-clock"><b>09:41</b><span>${t("星期三", "Wednesday")}</span></div>
          <div class="desktop-preview-search"><i></i>${t("搜索应用", "Search apps")}</div>
          <div class="desktop-preview-dock">${["launchpad", "home", "tools", "music", "settings"].map(art).join("")}</div>
          <div class="desktop-preview-grid">${["home", "clock", "todo", "tools", "music", "settings", "dock", "control-center"].map(art).join("")}</div>
          <div class="desktop-preview-widgets"><div><b>19°</b><span>${t("晴间多云", "Partly cloudy")}</span></div><div>${art("todo")}<span>${t("今日待办", "Today’s tasks")}</span></div></div>
        </div>
        <div class="desktop-preview-controls" role="group" aria-label="${t("桌面预览", "Desktop preview")}">
          ${modes.map(([id, zh, en]) => `<button type="button" data-home-preview="${id}" aria-pressed="${id === mode}">${t(zh, en)}</button>`).join("")}
        </div>
      </div>
    </section>
    <section class="desktop-content" data-home-configuration aria-labelledby="desktop-config-heading">
      <h2 id="desktop-config-heading" tabindex="-1">${t("桌面配置", "Desktop configuration")}</h2>
      <div class="CardGrid desktop-tools">${modules.map(item=>card(item,state)).join("")}</div>
      <h2>${t("桌面卡片","Desktop widgets")}</h2>
      <div class="CardGrid">${widgets.map(item=>card(item,state,true)).join("")}</div>
    </section>
  </div>`;
}
export function syncMusicDesktopControls(root,state,action='music-toggle') {
  root.querySelectorAll(`[data-action="${action}"]`).forEach(button=>{
    button.classList.toggle('checked',state.enabled);
    button.setAttribute('aria-checked',String(state.enabled));
    button.disabled=state.pending;
  });
}
