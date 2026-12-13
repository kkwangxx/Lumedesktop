import { escapeHTML as html } from "./dom.js";
import { t } from "./localization.js";
import { settingsFrame } from "./settings-frame.js";
import { settingsRange } from "./settings-range.js";
import { mountInterfaceScaleControl } from "./interface-scale-control.js";

export function mountApplicationSettings(host, {bridge, onLanguage}) {
  let state = {revision:-1, language:"zh-CN", uiTheme:"dark-violet", interfaceScale:75, gamePrograms:[]};
  let visible = false;
  let scale;
  let pending = false;
  let disconnected = false;
  const events = new AbortController();

  function request(action, fields = {}) {
    if (pending || state.busy) return false;
    const sent = bridge.applicationSettings(action, fields);
    disconnected = !sent;
    pending = sent && !["snapshot","chooseGame","chooseDataDirectory"].includes(action);
    if (visible) sync();
    return sent;
  }
  function sync() {
    const busy = pending || state.busy || state.revision < 0;
    const panel = host.querySelector(".desktop-preferences");
    panel.querySelectorAll("input,button,select").forEach(control => {control.disabled=busy;});
    panel.querySelector("#language").value = state.language;
    panel.querySelector("#uiTheme").value = state.uiTheme;
    panel.querySelector("#autostart").checked = !!state.autostart;
    panel.querySelector("code").textContent = state.pendingDataDirectory || state.dataDirectory || "—";
    panel.querySelector(".directory-note").hidden = !state.pendingDataDirectory;
    panel.querySelector(".game-list").innerHTML = state.gamePrograms.map((program,index) =>
      `<div><code>${html(program)}</code><button data-remove="${index}">${t("移除","Remove")}</button></div>`).join("");
    panel.querySelectorAll("[data-remove]").forEach(button => {button.disabled=busy;});
    scale.sync(state.interfaceScale,busy,t("缩放比例","Scale"));
    const status = panel.querySelector("[role=status]");
    status.textContent = disconnected ? t("宿主未连接","Host disconnected") :
      state.dataDirectoryError || state.error ? t("设置未能应用","Could not apply settings") +
        ` (${state.dataDirectoryError || state.error})` : "";
  }
  function show() {
    visible = true;
    scale?.dispose();
    const title = t("设置","Settings");
    const body = `<div class="desktop-preferences">
      <label>${t("语言","Language")}<select id="language">
        <option value="zh-CN">简体中文</option><option value="zh-TW">繁體中文</option><option value="en">English</option>
      </select></label>
      <label>${t("主题","Theme")}<select id="uiTheme">
        <option value="dark-violet">${t("深色","Dark")}</option><option value="light-blue">${t("浅色","Light")}</option>
      </select></label>
      <label>${t("开机自启动","Start at sign-in")}<input id="autostart" type="checkbox" role="switch"></label>
      <div data-interface-scale-control>${settingsRange("application-interface-scale",t("界面缩放","Interface scale"),
        state.interfaceScale,50,75,"%",true,"app-settings","interfaceScale")}</div>
      <div><strong>${t("数据目录","Data folder")}</strong>
        <div><code></code><button data-pick="chooseDataDirectory">${t("更改目录","Change folder")}</button></div>
        <p class="directory-note">${t("重启 Lume 后迁移数据。","Restart Lume to move your data.")}</p>
      </div>
      <div><div><strong>${t("游戏模式","Game mode")}</strong>
        <button data-pick="chooseGame">${t("添加游戏","Add game")}</button></div>
        <div class="game-list"></div>
      </div>
      <p role="status"></p>
    </div>`;
    host.innerHTML = settingsFrame({title, tab:"settings", scope:"applicationSettings", body,
      backLabel:t("返回","Back"),navigationPages:[["settings",t("常规","General")]]});
    scale = mountInterfaceScaleControl(host.querySelector("[data-interface-scale-control]"), {
      onPreview:value=>bridge.applicationSettings("previewInterfaceScale",{value}),
      onCommit:value=>request("interfaceScale",{value}),
    });
    sync();
  }
  host.addEventListener("change", event => {
    if (!visible) return;
    const {id, value, checked} = event.target;
    if (id === "autostart") request(id,{value:checked});
    if (id === "language" || id === "uiTheme") request(id,{value});
  }, {signal:events.signal});
  host.addEventListener("click", event => {
    if (!visible) return;
    const button = event.target.closest("button");
    if (button?.dataset.pick) request(button.dataset.pick);
    if (button?.dataset.remove !== undefined) request("removeGame",{value:Number(button.dataset.remove)});
  }, {signal:events.signal});
  return {
    show,
    hide() {
      visible = false;
      scale?.dispose();
      scale = null;
    },
    requestSnapshot:()=>request("snapshot"),
    handleMessage(message) {
      if (message.type !== "app-settings-state") return false;
      if (message.revision < state.revision) return true;
      const languageChanged = message.language !== state.language;
      state = message;
      pending = false;
      disconnected = false;
      document.documentElement.dataset.uiTheme = state.uiTheme;
      if (languageChanged) onLanguage(state.language);
      if (visible) languageChanged ? show() : sync();
      return true;
    },
    dispose() {
      events.abort();
      scale?.dispose();
    },
  };
}
