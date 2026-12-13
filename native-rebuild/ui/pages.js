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

export function home(state) {
  return `<div class="ExperienceRoot desktop-home">
    <div class="desktop-content">
      <h1>Lume</h1>
      <div class="CardGrid desktop-tools">${modules.map(item=>card(item,state)).join("")}</div>
      <h2>${t("桌面卡片","Desktop widgets")}</h2>
      <div class="CardGrid">${widgets.map(item=>card(item,state,true)).join("")}</div>
    </div>
  </div>`;
}
export function syncMusicDesktopControls(root,state,action='music-toggle') {
  root.querySelectorAll(`[data-action="${action}"]`).forEach(button=>{
    button.classList.toggle('checked',state.enabled);
    button.setAttribute('aria-checked',String(state.enabled));
    button.disabled=state.pending;
  });
}
