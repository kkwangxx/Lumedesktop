import { createBridge } from "./bridge.js";
import { prepareInitialView } from "./startup.js";
import {mountSettingsSelect} from './settings-frame.js';
import {mountSettingsChoice} from './settings-choice.js';
import {mountSettingsRanges} from './settings-range.js';
import {mountInteractionMotion} from './interaction-motion.js';
import {
  initialState,
  reduce,
  createClockPreviewTimer,
  createVisibilityCleanup,
} from "./state.js";
import { mountTitlebar } from "./titlebar.js";
import {
  home,
  syncMusicDesktopControls,
} from "./pages.js";
import {updateClockPreview} from './clock.js';
import {mountDockSummonShortcut,syncDockControls} from './dock.js';
import {createComponentSettingsController} from './component-settings.js';
import {createComponentSettingsCommands} from './component-settings-commands.js';
import {mountOrganizerTitleEditor} from './organizer.js';
import {mountTodoBoards} from './todo-board.js';
import {mountGlassSettings} from './glass-settings.js';
import { isWindowDragTarget } from "./window-interaction.js";
import {createMusicDesktop,musicDesktopPage,syncMusicDesktopSettings} from './music-desktop.js';
import { mountApplicationSettings } from "./application-settings.js";
import { createNoticeController } from "./notice.js";
import { setLanguage, t } from "./localization.js";
const bridge = createBridge();
let state = initialState(),
  musicDesktopState = {enabled:false,pending:false},
  tab = "settings",
  initialized = false;
let homeScroll = 0;
let homeMode = "dock";
const content = document.querySelector("#content"),
  app = document.querySelector("#app"),
  notice = document.querySelector("#notice");
const interactionMotion=mountInteractionMotion(app);
const notices = createNoticeController(notice);
const visibilityCleanup=createVisibilityCleanup(
  releaseHiddenPageResources,
  generation=>bridge.lifecycle("cleanup",generation),
);
const chosenMaterial=component=>component==='music'?musicDesktopState.material||'liquid-glass':state[component]?.material;
const glass=mountGlassSettings(content,{send:(action,fields)=>bridge.glassSettings(action,fields),
  isLiquid:component=>chosenMaterial(component)==='liquid-glass',
  isFrosted:component=>chosenMaterial(component)==='frosted-glass',
  isAcrylic:component=>chosenMaterial(component)==='acrylic'});
const componentCommands=createComponentSettingsCommands({getState:()=>state,request,
  send:(...command)=>bridge.send(...command),showNotice,resetGlass:component=>glass.reset(component)});
const musicDesktopController=createMusicDesktop({
  send:(action,fields)=>bridge.musicDesktop(action,fields),
  onChange:value=>{
    musicDesktopState=value;
    syncMusicDesktopControls(content,value);
    syncMusicDesktopSettings(content,value);
    glass.sync();
  },
  onError:()=>showNotice(t('桌面音乐组件操作失败，请重试','Could not update the desktop music widget.')),
});
const unmountOrganizerTitleEditor=mountOrganizerTitleEditor(content,{getState:()=>state,
  save:(collectionId,title)=>request('organizer','rename',collectionId,title)});
const unmountSelect=mountSettingsSelect(content,(id,value)=>id==='music-desktop-material'
  ? musicDesktopController.setMaterial(value) : componentCommands.select(id,value));
const unmountChoice=mountSettingsChoice(content);
const dockSummonShortcut=mountDockSummonShortcut(content,{
  getState:()=>state,onShortcut:code=>request('dock','summonShortcut',code),
  onCaptureChange:active=>bridge.send('dock','summonCapture',active),
});
const componentSettings=createComponentSettingsController({
  root:content,showNotice,
  afterSync:(scope,nextState)=>{
    if(scope==='dock'||scope==='all')dockSummonShortcut.sync();
    unmountChoice.refresh();
  },
});
// A per-style key such as "pulse.barWidth" becomes v1|spectrum|pulse|barWidth|N.
const unmountRanges=mountSettingsRanges(content,(scope,key,value)=>request(scope,...key.split('.'),value));
const todoBoards=mountTodoBoards(content,{bridge});
function showNotice(text, options) {
  notices.show(text, options);
}
const titlebar = mountTitlebar(
  document.querySelector("#titlebar"),
  bridge,
  showApplicationSettings,
);
const applicationSettings = mountApplicationSettings(content, {
  bridge,
  onLanguage: (language) => {
    setLanguage(language);
    document.documentElement.lang = language;
    titlebar.setLanguage(language);
    if (initialized && state.view !== "applicationSettings") render();
  },
});
function showApplicationSettings() {
  if (state.view !== "applicationSettings") dispatch({type:"navigate",view:"applicationSettings"});
}
function openMusicDesktopSettings() {
  tab='settings';
  if(state.view==='musicDesktop')render();
  else dispatch({type:'navigate',view:'musicDesktop'});
  if(!musicDesktopState.pending)musicDesktopController.load();
}
function dispatch(event) {
  const previousState=state;
  state = reduce(state, event);
  glass.sync();  // The glass controls follow the component's material.
  if(event.type==='host' && event.message.type==='music-desktop-state') {
    musicDesktopController.receive(event.message);
    return;
  }
  if (event.type === "host" && event.message.type === "resource-snapshot") {
    return;
  }
  if (componentSettings.receive(event,previousState,state)) {
    return;
  } else if (event.type === "host" && event.message.type === "window") {
    app.classList.toggle("fullscreen", state.fullscreen);
    titlebar.update(state.fullscreen);
  } else if(state!==previousState) render();
}
function render() {
  const previousHome = content.querySelector(".desktop-home");
  if (previousHome) homeScroll = previousHome.scrollTop;
  interactionMotion.capture();
  dockSummonShortcut.cancel();
  if (state.view !== "applicationSettings") applicationSettings.hide();
  app.classList.toggle("fullscreen", state.fullscreen);
  titlebar.update(state.fullscreen);
  switch (state.view) {
    case "applicationSettings":
      applicationSettings.show();
      break;
    case "home":
      content.innerHTML = home({...state,musicDesktop:musicDesktopState}, homeMode);
      content.querySelector(".desktop-home").scrollTop = homeScroll;
      break;
    case "musicDesktop":
      content.innerHTML = musicDesktopPage(musicDesktopState,tab);
      break;
    default: {
      const page=componentSettings.render(state.view,state,tab);
      if(page!==undefined){content.innerHTML=page;break;}
      throw new Error(`Unknown page: ${state.view}`);
    }
  }
  componentSettings.syncScopes(['dock',...(state.view==='weather'?['weather']:[])],state);
  glass.sync();
  unmountChoice.refresh();
  updateVisibility();
}
function updateClock() {
  updateClockPreview(
    content.querySelector(".clock-preview"),
    state.clock.style,
    new Date(),
    state.clock,
  );
}
// Timers exist only while their surface is visible; no polling while minimized.
const clockTimer = createClockPreviewTimer(updateClock);
function updateVisibility() {
  clockTimer.update({
    nativeVisible: state.visible,
    documentVisible: document.visibilityState === "visible",
    view: state.view,
    tab,
    previewOpen: !!content.querySelector(".clock-preview-disclosure")?.open,
  });
  if(!state.visible || document.hidden)dockSummonShortcut.cancel();
}
function releaseHiddenPageResources() {
  dockSummonShortcut.cancel();
}
function request(scope, key, ...values) {
  if ((scope === 'clock' ? state.status : state[`${scope}Status`]) === 'saving') return;
  if (scope==='dock' && state[`${scope}Status`]==='loading') return;
  if (bridge.send(scope, key, ...values))
    dispatch({ type: "request", scope, key, value:values[0] });
  else dispatch({ type: "unavailable", scope });
}
content.addEventListener("click", (event) => {
  const button = event.target.closest("button");
  if (!button || button.disabled || button.getAttribute('aria-disabled')==='true') return;
  notices.dismiss();
  if (button.hasAttribute("data-home-settings")) {
    const configuration = content.querySelector("[data-home-configuration]");
    configuration.querySelector("h2").focus({preventScroll:true});
    configuration.scrollIntoView({
      block:"start",
      behavior:matchMedia("(prefers-reduced-motion: reduce)").matches ? "instant" : "smooth",
    });
  } else if (button.dataset.homePreview) {
    homeMode = button.dataset.homePreview;
    const showcase = button.closest(".desktop-showcase");
    showcase.dataset.homeMode = homeMode;
    showcase.querySelectorAll("[data-home-preview]").forEach(control => {
      control.setAttribute("aria-pressed", String(control === button));
    });
  } else if (button.dataset.view) {
    tab = button.dataset.view === "todayTodo" ? "todo" : button.dataset.view === "dock" ? "dock" : "settings";
    dispatch({ type: "navigate", view: button.dataset.view });
  } else if (button.dataset.action === "back") {
    tab = "settings";
    dispatch({ type: "back" });
  } else if (button.dataset.open) {
    const id = button.dataset.open;
    if(id==="music")return openMusicDesktopSettings();
    tab = id === "todayTodo" ? "todo" : id === "dock" ? "dock" : "settings";
    dispatch({type:"navigate",view:id});
  } else if (button.dataset.dockScreen!==undefined) {
    const screen=Number(button.dataset.dockScreen);
    if(Number.isInteger(screen)&&screen>=0&&screen<=state.dock.screenCount&&screen!==state.dock.screen)request('dock','screen',screen);
  } else if (button.dataset.dockRunningPreview!==undefined) {
    const preview=button.dataset.dockRunningPreview==='true';
    if(state.dock.showRunning&&preview!==state.dock.runningPreview)request('dock','runningPreview',preview);
  } else if (button.dataset.dockSummonMode) {
    const mode=button.dataset.dockSummonMode;
    if(state.dock.summonEnabled&&mode!==state.dock.summonMode)request('dock','summonMode',mode);
  } else if (button.dataset.dockMaterial) {
    if(button.dataset.dockMaterial!==state.dock.material)request('dock','material',button.dataset.dockMaterial);
  } else if (button.dataset.dockPosition) {
    if(button.dataset.dockPosition!==state.dock.positionMode)request('dock','positionMode',button.dataset.dockPosition);
  } else if (componentCommands.action(button.dataset.action)) return;
  else if (button.dataset.action === "music-toggle" || button.dataset.musicAction === "desktop-enabled")
    musicDesktopController.setEnabled(!musicDesktopState.enabled);
  else if (button.dataset.tab) {
    tab = button.dataset.tab;
    render();
  }
});
content.addEventListener("pointerdown", (event) => {
  if (event.button !== 0 || !isWindowDragTarget(event.target)) return;
  if (bridge.send("window", "drag")) event.preventDefault();
}, true);
content.addEventListener("input", (event) => {
  if(componentCommands.input(event.target))return;
});
content.addEventListener("change", (event) => {
  if(event.target.id==='dock-edge'){
    const edge=event.target.value;
    if(event.target.disabled||!['top','bottom','left','right'].includes(edge)){syncDockControls(content,state);return;}
    if(edge!==(state.dock.edge??'bottom'))request('dock','edge',edge);
    return;
  }
  if(componentCommands.change(event.target))return;
});
// Native <details> toggle events do not bubble; capture also covers new pages.
content.addEventListener(
  "toggle",
  (event) => {
    if (event.target.matches(".clock-preview-disclosure")) updateVisibility();
  },
  true,
);
document.addEventListener("visibilitychange", updateVisibility);
const unsubscribe = bridge.subscribe((message) => {
  interactionMotion.capture();
  if(message.type==='glass-settings-state'){glass.receive(message);return;}
  if(message.type==='todo-board-state'){todoBoards.receive(message);return;}
  if (applicationSettings.handleMessage(message)) return;
  if (message.type === "navigate") {
    if(message.page==="applicationSettings")return showApplicationSettings();
    if(message.page==="music")return openMusicDesktopSettings();
    tab=message.page==="todayTodo"?"todo":message.page==="dock"?"dock":"settings";
    state={...state,view:message.page,history:["home"]};
    render();
  } else if (message.type === "visibility") {
    state = reduce(state, { type: "host", message });
    updateVisibility();
    if (!message.visible && state.visible === false &&
      state.visibilityGeneration === message.generation)
      visibilityCleanup.acknowledge(message.generation);
  } else dispatch({ type: "host", message });
});
window.addEventListener("beforeunload", () => {
  glass.dispose();
  dockSummonShortcut.dispose();
  interactionMotion.dispose();
  todoBoards.dispose();
  notices.dispose();
  musicDesktopController.dispose();
  unmountSelect();
  unmountOrganizerTitleEditor();
  unmountChoice();
  unmountRanges();
  clockTimer.dispose();
  applicationSettings.dispose();
  titlebar.dispose();
  unsubscribe();
});
render();
initialized = true;
prepareInitialView(content).then(() => {
  if (!bridge.send("ready")) dispatch({ type: "unavailable", scope:"all" });
  else {
    applicationSettings.requestSnapshot();
  }
}).catch(() => {
  // Keep the native startup deadline active; its visible error path handles
  // missing local assets instead of declaring an incomplete first page ready.
  showNotice(t("首页资源加载失败，请检查安装包内的界面资源。","Could not load home page resources. Check the UI resources in the installation package."));
});
