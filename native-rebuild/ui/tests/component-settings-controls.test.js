import test, {afterEach} from 'node:test';
import assert from 'node:assert/strict';
import {initialState} from '../state.js';
import {setLanguage} from '../localization.js';
import {clockPage} from '../clock.js';
import {calendarPage} from '../calendar.js';
import {weatherPage} from '../weather.js';
import {almanacPage} from '../almanac.js';
import {performancePage} from '../performance.js';
import {organizerPage} from '../organizer.js';

const components=[
  ['clock',clockPage,['clock-style']],
  ['calendar',calendarPage,['calendar-theme','calendar-material','calendar-panelColor','calendar-textColor','calendar-highlightColor']],
  ['weather',weatherPage,['weather-material']],
  ['almanac',almanacPage,['almanac-material']],
  ['performance',performancePage,['performance-material']],
  ['organizer',organizerPage,['organizer-title','organizer-material','organizer-icon-scale','organizer-icon-spacing','organizer-show-names']],
];
const action=scope=>scope==='clock'?'toggle':`${scope}-toggle`;
const reset=scope=>scope==='clock'?'reset':`${scope}-reset`;
afterEach(()=>setLanguage('zh-CN'));

for(const [scope,page,controls] of components) {
  test(`${scope}：设置和详情移除主开关，但保留参数、子开关、重置和导航`,()=>{
    for(const language of ['zh-CN','en']) {
      setLanguage(language);
      for(const enabled of [false,true]) {
        for(const status of ['idle','loading','saving','error','unavailable','saved']) {
          const state=initialState();
          state[scope].enabled=enabled;
          state[scope==='clock'?'status':`${scope}Status`]=status;
          state[scope==='clock'?'error':`${scope}Error`]=status==='error'?'runtime':'';
          for(const tab of ['settings','details']) {
            const html=page(state,tab);
            assert.equal(html.includes(`data-action="${action(scope)}"`),false,
              `${language}/${status}/${tab} 不应出现主开关`);
            assert.doesNotMatch(html,/>启用组件<|>启用功能<|>Enable widget<|>Enable feature</);
            assert.ok(html.includes(`data-settings-scope="${scope}"`));
            for(const key of ['data-action="back"','data-tab="settings"','data-tab="details"','class="status '])
              assert.ok(html.includes(key),`${scope} 保留 ${key}`);
            if(tab==='settings') {
              for(const control of controls)
                assert.match(html,new RegExp(`(?:id|data-action)="${control}"`),`${scope} 保留 ${control}`);
              assert.ok(html.includes(`data-action="${reset(scope)}"`),`${scope} 保留重置`);
            } else assert.ok(html.includes('<p>'),`${scope} 保留详情说明`);
          }
        }
      }
    }
  });
}
