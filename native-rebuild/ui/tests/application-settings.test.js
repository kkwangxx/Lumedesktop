import test from 'node:test';
import assert from 'node:assert/strict';
import {createBridge, validHostMessage} from '../bridge.js';

test('local settings accept saved values and reject retired commands',()=>{
  const sent=[];
  const bridge=createBridge({postMessage:message=>sent.push(message)});
  for(const action of ['checkUpdate','installUpdate','chooseWallpaperDirectory','login']){
    assert.equal(bridge.applicationSettings(action),false);
  }
  assert.deepEqual(sent,[]);
  assert.equal(bridge.applicationSettings('interfaceScale',{value:49}),false);
  assert.equal(bridge.applicationSettings('interfaceScale',{value:75}),true);
  assert.deepEqual(sent,[{version:1,scope:'app-settings',action:'interfaceScale',value:75}]);
  const snapshot={version:1,type:'app-settings-state',revision:2,language:'zh-CN',uiTheme:'light-blue',
    interfaceScale:75,autostart:false,gamePrograms:[],dataDirectory:'C:\\Data',busy:false,error:''};
  assert.equal(validHostMessage(snapshot),true);
  assert.equal(validHostMessage({...snapshot,language:'invalid'}),false);
  assert.equal(validHostMessage({...snapshot,gamePrograms:['']}),false);
  assert.equal(validHostMessage({...snapshot,pendingDataDirectory:'D:\\Data'}),true);
  assert.equal(validHostMessage({version:1,type:'navigate',page:'applicationSettings',section:'user'}),false);
});
